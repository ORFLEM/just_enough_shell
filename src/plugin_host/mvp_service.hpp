#pragma once

#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>
#include <thread>

#include "plugin_host/mvp_facet_wire.hpp"
#include "plugin_host/mvp_model.hpp"

namespace JES::mvp {
struct ServiceOperation {
    unsigned port;
    std::string path;
    bool operator==(const ServiceOperation&) const=default;
};
using ServiceGrants=std::map<std::string,ServiceOperation>;

inline bool service_path(std::string_view path) {
    if(path.size()<2||path.size()>160||path.front()!='/'||path.back()=='/'||
       path.find("//")!=path.npos)return false;
    return path.find_first_not_of("/abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==path.npos;
}

inline ServiceGrants service_grants(const std::vector<std::string>& requested,
        const nlohmann::json& manifest,const nlohmann::json& owner) {
    if(std::ranges::find(requested,"service.local")==requested.end())return {};
    const auto names=manifest.find("local_services"), selection=owner.find("mvp_services");
    if(names==manifest.end()||!names->is_array()||names->size()>8||
       selection==owner.end()||!selection->is_object()||selection->size()>8)return {};
    ServiceGrants out;
    for(const auto& name:*names) {
        if(!name.is_string()||!mvp_facet::action_name(name.get_ref<const std::string&>()))return {};
        const auto key=name.get<std::string>();
        const auto conf=selection->find(key);
        if(conf==selection->end()||!conf->is_object()||conf->size()!=4||
           conf->value("address",nlohmann::json())!="127.0.0.1"||
           conf->value("method",nlohmann::json())!="POST")continue;
        const auto port=conf->find("port"), path=conf->find("path");
        if(port==conf->end()||!port->is_number_integer()||*port<1||*port>65535||
           path==conf->end()||!path->is_string()||!service_path(path->get_ref<const std::string&>()))continue;
        out.emplace(key,ServiceOperation{port->get<unsigned>(),path->get<std::string>()});
    }
    return out;
}

namespace service_detail {
using Json=nlohmann::json;
struct Ndjson {
    static constexpr std::size_t max_records=128, max_bytes=10*1024, max_line=8192, max_header=8192;
    std::string pending;
    std::size_t records=0,bytes=0;
    bool ready=false;
    const std::function<bool(Json)>& emit;

    bool header(std::string_view raw) {
        const auto eol=raw.find("\r\n");
        if(eol==raw.npos)return false;
        const auto status=raw.substr(0,eol);
        if(status!="HTTP/1.1 200"&&!status.starts_with("HTTP/1.1 200 ")&&
           status!="HTTP/1.0 200"&&!status.starts_with("HTTP/1.0 200 "))return false;
        bool content_type=false;
        for(auto pos=eol+2;pos<raw.size();) {
            const auto n=raw.find("\r\n",pos);
            const auto line=raw.substr(pos,n-pos);
            const auto colon=line.find(':');
            if(colon==line.npos)return false;
            std::string key(line.substr(0,colon));
            for(auto& c:key)if(c>='A'&&c<='Z')c+='a'-'A';
            if(key=="content-type") {
                if(content_type)return false;
                auto value=line.substr(colon+1);
                const auto begin=value.find_first_not_of(" \t");
                if(begin==value.npos)return false;
                value.remove_prefix(begin);
                value=value.substr(0,value.find(';'));
                const auto end=value.find_last_not_of(" \t");
                if(end==value.npos||value.substr(0,end+1)!="application/x-ndjson")return false;
                content_type=true;
            }
            if(n==raw.npos)break;
            pos=n+2;
        }
        return content_type;
    }

    bool line(std::string_view raw) {
        if(raw.ends_with('\r'))raw.remove_suffix(1);
        if(raw.empty())return true;
        if(raw.size()>max_line||++records>max_records)return false;
        Json parsed;
        try {parsed=mvp_facet::parse_wire(raw);}
        catch(const std::exception&) {return false;}
        if(!parsed.is_object()||!mvp_facet::valid_data(parsed,2))return false;
        bytes+=parsed.dump().size()+1;
        if(bytes>max_bytes)return false;
        return emit(std::move(parsed));
    }

    bool read(std::string_view chunk) {
        pending.append(chunk);
        if(!ready) {
            const auto end=pending.find("\r\n\r\n");
            if(end==pending.npos)return pending.size()<=max_header;
            if(end>max_header||!header(std::string_view(pending).substr(0,end)))return false;
            ready=true;
            pending.erase(0,end+4);
        }
        std::size_t pos=0;
        for(auto end=pending.find('\n');end!=pending.npos;end=pending.find('\n',pos)) {
            if(!line(std::string_view(pending).substr(pos,end-pos)))return false;
            pos=end+1;
        }
        pending.erase(0,pos);
        return pending.size()<=max_line;
    }

    bool finished(){return ready&&pending.empty()&&records>0;}
};
}

inline bool request_service(const ServiceOperation& operation,const std::string& body,
        const std::atomic_bool& canceled,const std::function<bool(nlohmann::json)>& emit) {
    if(!service_path(operation.path)||operation.port==0||operation.port>65535||body.size()>16*1024)return false;
    service_detail::Ndjson decoder{.emit=emit};
    const auto result=model_detail::exchange(operation.port,operation.path,body,&canceled,
        [&](std::string_view bytes){return decoder.read(bytes);});
    return result.at("ok").get<bool>()&&decoder.finished();
}

struct ServiceFeed {
    using Json=nlohmann::json;
    struct Snapshot {unsigned revision;Json data;};
    std::mutex mutex;
    unsigned revision=0;
    bool running=false;
    std::atomic_bool canceled=false;
    Json data={{"status","idle"},{"operation",""},{"events",Json::array()}};
    static inline std::atomic_uint inflight=0;

    unsigned current() {
        std::lock_guard lock(mutex);
        return revision;
    }
    Snapshot snapshot() {
        std::lock_guard lock(mutex);
        return {revision,data};
    }
    void stop() {
        std::lock_guard lock(mutex);
        if(!running||canceled.load())return;
        canceled.store(true);
        data["status"]="canceled";
        ++revision;
    }
    static void start(const std::shared_ptr<ServiceFeed>& feed,const ServiceGrants& grants,
            bool gesture,const Json& proposal,const std::atomic_bool& action_canceled) {
        if(!gesture||!proposal.is_object()||proposal.size()!=2)return;
        const auto name=proposal.find("operation"), body=proposal.find("body");
        if(name==proposal.end()||!name->is_string()||body==proposal.end()||
           !body->is_object()||!mvp_facet::valid_data(*body))return;
        const auto operation=grants.find(name->get_ref<const std::string&>());
        if(operation==grants.end())return;
        const auto bytes=body->dump();
        if(bytes.size()>16*1024)return;
        std::lock_guard lock(feed->mutex);
        if(feed->running||action_canceled.load())return;
        if(inflight.fetch_add(1)>=4) {
            inflight.fetch_sub(1);
            feed->data={{"status","busy"},{"operation",*name},{"events",Json::array()}};
            ++feed->revision;
            return;
        }
        feed->canceled.store(false);
        feed->running=true;
        feed->data={{"status","running"},{"operation",*name},{"events",Json::array()}};
        ++feed->revision;
        try {
            std::thread([feed,target=operation->second,bytes]{
                bool ok=false;
                try {
                    ok=request_service(target,bytes,feed->canceled,[&](Json event) {
                        std::lock_guard feedback(feed->mutex);
                        if(feed->canceled.load())return false;
                        feed->data["events"].push_back(std::move(event));
                        ++feed->revision;
                        return true;
                    });
                } catch(...) {}
                std::lock_guard feedback(feed->mutex);
                feed->data["status"]=feed->canceled.load()?"canceled":ok?"done":"error";
                feed->running=false;
                ++feed->revision;
                inflight.fetch_sub(1);
            }).detach();
        } catch(...) {
            feed->data["status"]="error";
            feed->running=false;
            ++feed->revision;
            inflight.fetch_sub(1);
        }
    }
};
}
