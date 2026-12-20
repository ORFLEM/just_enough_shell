#pragma once
#include "plugin_host/mvp_backend.hpp"
#include "plugin_host/mvp_facet_wire.hpp"
#include "plugin_host/mvp_service.hpp"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <fcntl.h>
#include <memory>
#include <unistd.h>
#include <future>
#include <optional>
#include <sstream>
#include <thread>

namespace JES::mvp {
using Json=nlohmann::json;
namespace fs=std::filesystem;
struct Layout {
    float width,height,pad,gap,font;
    bool operator==(const Layout&) const=default;
};

inline std::vector<fs::path> evaluator_roots() {
    // Supplied by trusted package wrapping, never by plugin manifests.
    std::vector<fs::path> paths;
    const auto* content=std::getenv("JES_FACET_RUNTIME_ROOTS");
    if(!content) return paths;
    std::istringstream input(content);
    for(std::string path;std::getline(input,path,':')&&paths.size()<128;)
        if(!path.empty()) paths.emplace_back(std::move(path));
    return paths;
}

struct Session {
    struct Result { bool ok=false; Json nodes,state; std::string error; ServiceFeed::Snapshot service; };
    fs::path package, disabled;
    std::string entry, source, view, key;
    Json settings=Json::object(), state=Json::object(), nodes=Json::array();
    BackendPolicy policy;
    unsigned model_port=0;
    ServiceGrants services;
    std::shared_ptr<ServiceFeed> feed=std::make_shared<ServiceFeed>();
    ServiceFeed::Snapshot visible_service=feed->snapshot();
    std::chrono::steady_clock::time_point last_service_refresh{};
    struct Click {Json event;ServiceFeed::Snapshot service;};
    std::optional<Click> deferred_click;
    bool service_refresh=false;
    std::shared_ptr<std::atomic_bool> canceled=std::make_shared<std::atomic_bool>(false);
    ~Session(){stop();}
    void stop() {
        canceled->store(true);
        feed->stop();
        deferred_click.reset();
    }
    void grant_model(const Json& values) {
        if(std::find(policy.requested.begin(),policy.requested.end(),"model.chat")==policy.requested.end())return;
        if(const auto port=values.find("mvp_model_port");port!=values.end()&&port->is_number_integer()) {
            const auto candidate=port->get<std::int64_t>();
            if(candidate>0&&candidate<=65535)model_port=static_cast<unsigned>(candidate);
        }
    }
    std::shared_ptr<int> chosen_file;
    void grant_read(const Json& values) {
        if(std::find(policy.requested.begin(),policy.requested.end(),"fs.read")==policy.requested.end())return;
        const auto choice=values.find("mvp_read_file");
        if(choice==values.end()||!choice->is_string())return;
        const auto path=choice->get<std::string>();
        if(path.empty()||path.size()>4096||path.find(char(0))!=path.npos||path.front()!='/')return;
        if(const int fd=::open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);fd>=0) {
            chosen_file=std::shared_ptr<int>(new int(fd),[](int* f){::close(*f);delete f;});
            policy.read_files.push_back({"selected",fd});
        }
    }
    std::optional<Layout> current, sent;
    std::future<Result> pending;
    std::string failure;
    unsigned generation=0;
    bool started=false;
    static inline std::atomic_uint inflight=0;

    static fs::path quarantine(const std::string& uuid,const std::string& stamp) {
        fs::path p;
        if(const auto* xdg=std::getenv("XDG_STATE_HOME");xdg && fs::path(xdg).is_absolute()) p=xdg;
        else if(const auto* home=std::getenv("HOME");home && fs::path(home).is_absolute()) p=fs::path(home)/".local/state";
        if(p.empty())return {};
        return p/"JES"/"plugin-quarantine"/(uuid+"-"+stamp);
    }
    void block(std::string why) {
        stop();
        failure=std::move(why);
        nodes=Json::array();
        ++generation;
        if(disabled.empty())return;
        std::error_code e;
        fs::create_directories(disabled.parent_path(),e);
        if(!e) {
            const int fd=::open(disabled.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
            if(fd>=0) ::close(fd);
        }
    }

    bool tick() {
        if(pending.valid() && pending.wait_for(std::chrono::milliseconds(0))==std::future_status::ready) {
            try {
                auto result=pending.get();
                if(!result.ok)block(std::move(result.error));
                else {
                    if(visible_service.revision!=result.service.revision)
                        last_service_refresh=std::chrono::steady_clock::now();
                    visible_service=std::move(result.service);
                    state=std::move(result.state);
                    nodes=std::move(result.nodes);
                    ++generation;
                }
            } catch(...) {block("Plugin runtime failed");}
            if(deferred_click) {
                auto click=std::move(*deferred_click);
                deferred_click.reset();
                if(current==sent) queue(std::move(click.event),generation,std::move(click.service));
            }
            return true;
        }
        if(!pending.valid() && current && failure.empty()) {
            using namespace std::chrono_literals;
            if(current!=sent) queue();
            else if(feed->current()!=visible_service.revision &&
                    std::chrono::steady_clock::now()-last_service_refresh>=100ms) queue(nullptr,0,std::nullopt,true);
        }
        return false;
    }

    void queue(Json event=nullptr,unsigned token=0,
               std::optional<ServiceFeed::Snapshot> from_click=std::nullopt,bool refresh=false) {
        if(!failure.empty()||!current||(!event.is_null()&&(token!=generation||current!=sent)))return;
        if(pending.valid()) {
            if(service_refresh && event.is_object() && event.value("gesture",false) && !deferred_click)
                deferred_click=Click{std::move(event),visible_service};
            return;
        }
        if(inflight.fetch_add(1)>=4) {inflight.fetch_sub(1);return;}
        const Layout layout=*current;
        auto service=event.is_null()?feed->snapshot():from_click.value_or(visible_service);
        service_refresh=refresh;
        Json input{{"source",source},{"view",view},{"width",layout.width},{"height",layout.height},
            {"pad",layout.pad},{"gap",layout.gap},{"font",layout.font},{"settings",settings},
            {"state",state},{"service",service.data},{"projectId","Just Enough Shell"}};
        bool gesture=false;
        if(event.is_object()) {
            gesture=event.value("gesture",false);
            event.erase("gesture");
            input["event"]=std::move(event);
        }
        auto local_policy=policy;
        std::erase_if(local_policy.requested,[](const auto& cap){return cap!="fs.read";});
#ifdef JES_PACKAGED_BWRAP
        local_policy.bubblewrap=JES_PACKAGED_BWRAP;
#endif
        const bool init=!std::exchange(started,true);
        sent=current;
        canceled=std::make_shared<std::atomic_bool>(false);
        std::packaged_task<Result()> task(
            [input=std::move(input), local_policy=std::move(local_policy), path=package,
                backend=entry, lease=chosen_file, init, gesture, port=model_port, cancel=canceled,
                grants=services, stream=feed, service=std::move(service)]() mutable -> Result {
                struct Decrement { ~Decrement(){Session::inflight.fetch_sub(1);} } decrement;
                using namespace std::chrono_literals;
                std::error_code ec;
                auto app=fs::read_symlink("/proc/self/exe",ec);
                if(ec) return {.error="Facet runner not available"};
                BackendPolicy evaluator;
                evaluator.runtime_roots=evaluator_roots();
                evaluator.bubblewrap=local_policy.bubblewrap;
                evaluator.max_request_bytes=256*1024;
                evaluator.max_response_bytes=256*1024;
                const auto run_ui=[&]{
                    return run_backend(app.parent_path(),"jes-facet-runner",input,evaluator,2s);
                };
                const auto action=[&](const std::string& name,Json payload){
                    Json names=Json::array();
                    for(const auto& item:grants)names.push_back(item.first);
                    const auto invoke=[&](const std::string& command,Json data){
                        return run_backend(path,backend,Json{{"action",command},{"payload",std::move(data)},
                            {"state",input.at("state")},{"service",input.at("service")},
                            {"capabilities",{{"model_chat",port!=0},{"local_services",names}}}},local_policy,2s);
                    };
                    const auto apply_state=[&](const BackendResult& out) {
                        if(!out.ok()||!out.response.is_object())return false;
                        const auto s=out.response.find("state");
                        if(s==out.response.end()||s->dump().size()>32768)return false;
                        input["state"]=*s;
                        return true;
                    };
                    const auto out=invoke(name,std::move(payload));
                    if(!apply_state(out))return false;
                    const auto local=out.response.find("service_request");
                    const auto proposal=out.response.find("model_request");
                    if(local!=out.response.end()) {
                        if(name=="init"||proposal!=out.response.end())return false;
                        ServiceFeed::start(stream,grants,gesture,*local,*cancel);
                    }
                    if(proposal==out.response.end())return true;
                    if((name=="init"||name=="model.result")||!proposal->is_object())return false;
                    const auto messages=proposal->value("messages",Json::array());
                    auto result=request_local_model(gesture && port!=0,port,messages,cancel.get());
                    const auto completed=invoke("model.result",std::move(result));
                    return apply_state(completed)&&!completed.response.contains("model_request")&&!completed.response.contains("service_request");
                };
                if(init && !backend.empty() && !action("init",nullptr))
                    return {.error="Backend failed to initialize (or sandbox unavailable)"};
                auto rendered=run_ui();
                if(!rendered.ok()||!JES::mvp_facet::valid_reply(rendered.response))
                    return {.error="Facet failed in its sandbox"};
                const auto actions=rendered.response.value("actions",Json::array());
                if(!actions.is_array()||actions.size()>1||(!actions.empty()&&!input.contains("event")))
                    return {.error="Invalid Facet action"};
                if(!actions.empty()) {
                    const auto& a=actions.at(0);
                    const auto name=a.value("name",std::string{});
                    if(name.empty()||name.size()>48||(name=="init"||name=="model.result")||
                       name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")!=name.npos)
                        return {.error="Invalid plugin action name"};
                    if(name=="service.cancel") {
                        if(gesture)stream->stop();
                    } else if(!backend.empty() && !action(name,a.value("payload",Json(nullptr)))) {
                        return {.error="Plugin backend failed"};
                    }
                    input.erase("event");
                    service=stream->snapshot();
                    input["service"]=service.data;
                    rendered=run_ui();
                    if(!rendered.ok()||(!JES::mvp_facet::valid_reply(rendered.response)||!rendered.response.at("actions").empty()))
                        return {.error="Facet failed after plugin action"};
                }
                auto received=rendered.response.find("nodes");
                if(received==rendered.response.end()||!received->is_array())return {.error="Invalid Facet scene"};
                return {.ok=true,.nodes=std::move(*received),.state=std::move(input["state"]),.service=std::move(service)};
            });
        try {
            pending=task.get_future();
            std::thread(std::move(task)).detach();
        } catch(...) {inflight.fetch_sub(1);pending={};block("Plugin runtime not available");}
    }

    void resize(Layout layout) {
        current=layout;
        if(current!=sent)queue();
    }
};
}
