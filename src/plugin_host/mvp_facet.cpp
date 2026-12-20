#include "plugin_host/mvp_facet_wire.hpp"
#include <vw/facet_runtime.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <iostream>

namespace JES::mvp_facet {
facet::Value as_facet(const Json& j) {
    if(j.is_number()) return j.get<double>();
    if(j.is_boolean()) return j.get<bool>();
    if(j.is_string()) return j.get_ref<const std::string&>();
    if(j.is_array()) {
        facet::Value::List out;
        for(const auto& item:j) out.push_back(as_facet(item));
        return out;
    }
    if(j.is_object()) {
        facet::Value::Object out;
        for(auto i=j.begin();i!=j.end();++i) out.emplace(i.key(),as_facet(i.value()));
        return out;
    }
    return {};
}
Json as_json(const facet::Value& v,unsigned depth=0) {
    if(depth>8) throw std::runtime_error("Facet value depth");
    if(v.is_null()) return nullptr;
    if(v.is_number() && std::isfinite(v.number())) return v.number();
    if(v.is_bool()) return v.boolean();
    if(v.is_text() && v.text().size()<=8192) return v.text();
    if(v.is_color()) {
        const auto& c=v.color();
        const auto channel=[](float f){return static_cast<unsigned>(std::lround(255*std::clamp(f,0.f,1.f)));};
        char rgba[16]{};
        std::snprintf(rgba,sizeof rgba,"#%02x%02x%02x",channel(c[0]),channel(c[1]),channel(c[2]));
        return rgba;
    }
    if(v.is_list() && v.list().size()<=128) {
        auto out=Json::array();
        for(const auto& item:v.list()) out.push_back(as_json(item,depth+1));
        return out;
    }
    if(v.is_object() && v.object().size()<=64) {
        auto out=Json::object();
        for(const auto& [key,item]:v.object()) {
            if(key.size()>96) throw std::runtime_error("Facet value key limit");
            out[key]=as_json(item,depth+1);
        }
        return out;
    }
    throw std::runtime_error("unsupported or oversized Facet value");
}
Json evaluate(const Json& request) {
    if(!request.is_object() || !request.contains("source") || !request.contains("view") ||
       !bounded_string(request["source"],source_limit) || !bounded_string(request["view"],80))
        throw std::runtime_error("invalid Facet request");
    auto plugin=facet::Plugin::parse(request["source"].get<std::string>(),"plugin.facet");
    const auto state=request.value("state",Json::object()), settings=request.value("settings",Json::object());
    const auto service=request.value("service",Json{{"status","idle"},{"operation",""},{"events",Json::array()}});
    if(!valid_data(state) || !valid_data(settings) || !valid_data(service)) throw std::runtime_error("invalid Facet data");
    auto nodes=Json::array(), actions=Json::array();
    std::vector<facet::Value> callbacks;
    size_t count=0;
    unsigned depth=0;
    bool dispatching=false;
    Json* current=&nodes;
    std::string event_error;
    plugin.on_error([&](const std::exception& e){event_error=e.what();});
    plugin.set("projectId","Just Enough Shell").set("state",as_facet(state)).set("settings",as_facet(settings)).set("service",as_facet(service));
    plugin.set("actions",facet::Value::Object{{"call",[&](facet::Arguments args)->facet::Value {
        if(!dispatching || args.empty() || args.size()>2 || !args.front().is_text() ||
           !action_name(args.front().text()) || actions.size()>=8)
            throw std::runtime_error("invalid Facet action");
        auto payload=args.size()==2?as_json(args[1]):Json(nullptr);
        if(!valid_data(payload) || payload.dump().size()>16*1024)
            throw std::runtime_error("Facet action payload limit");
        actions.push_back({{"name",args.front().text()},{"payload",std::move(payload)}});
        return {};
    }}});
    for(const auto name:primitive_names) plugin.component(std::string(name),
        [&,name](vw::Ui& ui,const facet::Value& props,const facet::Children& children)->vw::Widget {
            if(++count>max_widgets || ++depth>12 || !props.is_object() || props.object().size()>28)
                throw std::runtime_error("Facet control limit");
            const auto* rule=primitive(name);
            auto node=Json{{"type",name},{"props",Json::object()},{"events",Json::object()},
                           {"children",Json::array()}};
            for(const auto& [key,value]:props.object()) {
                if(value.is_function()) {
                    if(callbacks.size()>=max_events || !one_of(rule->events,key))
                        throw std::runtime_error("unsupported Facet event");
                    node["events"][key]=callbacks.size();
                    callbacks.push_back(value);
                } else if(!value.is_null()) node["props"][key]=as_json(value);
            }
            const auto previous=current;
            current=&node["children"];
            children(ui);
            current=previous;
            --depth;
            current->push_back(std::move(node));
            return {.width=1.f,.height=1.f};
        });
    const auto dimension=[&](const char* key,double minimum,double maximum) {
        if(!request.contains(key) || !valid_number(request[key])) throw std::runtime_error("invalid Facet viewport");
        const auto n=request[key].get<double>();
        if(n<minimum || n>maximum) throw std::runtime_error("invalid Facet viewport");
        return n;
    };
    const std::array<facet::Value,5> args{dimension("width",1,viewport_limit),dimension("height",1,viewport_limit),
        dimension("pad",0,256),dimension("gap",0,256),dimension("font",1,128)};
    vw::Scene scratch;
    vw::Ui ui(scratch);
    plugin.view(ui,request["view"].get_ref<const std::string&>(),args);
    if(scratch.surface_configured || scratch.toplevel || scratch.session_lock ||
       !scratch.rectangles.empty() || !scratch.interactions.empty() || !valid_nodes(nodes))
        throw std::runtime_error("use one root with JES Spectralium and Dycon controls");
    if(const auto i=request.find("event");i!=request.end()) {
        if(!valid_event(*i)) throw std::runtime_error("invalid Facet callback request");
        const size_t id=(*i)["id"].get<size_t>();
        if(id>=callbacks.size()) throw std::runtime_error("unknown Facet callback");
        std::vector<facet::Value> event_args;
        for(const auto& value:(*i)["args"]) event_args.push_back(as_facet(value));
        dispatching=true;
        callbacks[id](event_args);
        if(!event_error.empty()) throw std::runtime_error(event_error);
    }
    return {{"nodes",std::move(nodes)},{"actions",std::move(actions)}};
}
}

int main(int argc,char**) try {
    using namespace JES::mvp_facet;
    if(argc!=1) return 2;
    std::string input;
    std::array<char,4096> buf{};
    while(std::cin.read(buf.data(),buf.size()) || std::cin.gcount()) {
        const auto n=static_cast<size_t>(std::cin.gcount());
        if(input.size()+n>wire_limit) return 2;
        input.append(buf.data(),n);
    }
    if(!std::cin.eof()) return 2;
    const auto reply=evaluate(parse_wire(input));
    if(!valid_reply(reply)) return 3;
    const auto output=reply.dump();
    if(output.size()>wire_limit) return 3;
    std::cout<<output;
    return std::cout?0:4;
} catch(const std::exception& e) {
    // Diagnostic text only; the supervisor controls whether it is persisted.
    std::cerr<<std::string_view(e.what()).substr(0,512)<<'\n';
    return 3;
}
