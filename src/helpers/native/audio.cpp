// PulseAudio-native helper. PipeWire exposes the same protocol via pipewire-pulse.
#include <pulse/pulseaudio.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <optional>

namespace {
using Json=nlohmann::json;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
const char* text(const char* x){return x?x:"";}
void emit(const Json& j) {
    std::cout << j.dump(-1,' ',false,Json::error_handler_t::replace) << '\n' << std::flush;
}
struct Reply {bool done=false,ok=false;};
struct List : Reply {Json rows;};
struct Server : Reply {std::string sink,source;};
struct Device : Reply {pa_cvolume volume{};bool mute=false;};
int percent(const pa_cvolume& x){
    return x.channels?int((uint64_t(x.values[0])*100+PA_VOLUME_NORM/2)/PA_VOLUME_NORM):0;
}
const char* state(pa_sink_state_t s) {
    switch(s){case PA_SINK_RUNNING:return "RUNNING";case PA_SINK_IDLE:return "IDLE";
        case PA_SINK_SUSPENDED:return "SUSPENDED";default:return "INVALID";}
}
const char* state(pa_source_state_t s) {
    switch(s){case PA_SOURCE_RUNNING:return "RUNNING";case PA_SOURCE_IDLE:return "IDLE";
        case PA_SOURCE_SUSPENDED:return "SUSPENDED";default:return "INVALID";}
}
Json row(const pa_card_info& card) {
    auto active=card.active_profile2?text(card.active_profile2->name):
        card.active_profile?text(card.active_profile->name):"";
    Json profiles;
    if(card.profiles2) {
        for(auto p=card.profiles2;*p;++p)
            profiles.push_back({{"name",text((*p)->name)},{"description",text((*p)->description)},
                                {"available",(*p)->available!=0},{"active",std::string_view(text((*p)->name))==active}});
    } else for(uint32_t i=0;i<card.n_profiles;++i) {
        const auto& p=card.profiles[i];
        profiles.push_back({{"name",text(p.name)},{"description",text(p.description)},
                            {"available",false},{"active",std::string_view(text(p.name))==active}});
    }
    return {{"id",card.index},{"name",text(card.name)},{"driver",text(card.driver)},{"active_profile",active},{"profiles",std::move(profiles)}};
}
template<class T>
Json device(const T& x,const char* kind) {
    return {{"id",x.index},{"name",text(x.name)},{"description",text(x.description)},{"driver",text(x.driver)},
        {"state",state(x.state)},{"volume",percent(x.volume)},{"muted",x.mute!=0},{"default",false},{"kind",kind}};
}
Json row(const pa_sink_info& x){return device(x,"sink");}
Json row(const pa_source_info& x){return device(x,"source");}
template<class T>
void collect_cb(pa_context*,const T* info,int end,void* arg) noexcept {
    auto& out=*static_cast<List*>(arg);
    try {
        if(end) {out.done=true;out.ok=end>0;}
        else if(info&&!out.done)out.rows.push_back(row(*info));
    } catch(...) {out.done=true;out.ok=false;}
}
template<class T>
void inspect_cb(pa_context*,const T* info,int end,void* arg) noexcept {
    auto& out=*static_cast<Device*>(arg);
    if(end){out.done=true;out.ok=end>0&&out.volume.channels>0;}
    else if(info){out.volume=info->volume;out.mute=info->mute!=0;}
}
void server_cb(pa_context*,const pa_server_info* info,void* arg) noexcept {
    auto& out=*static_cast<Server*>(arg);
    try {if(info){out.sink=text(info->default_sink_name);out.source=text(info->default_source_name);out.ok=true;}}
    catch(...) {out.ok=false;}
    out.done=true;
}
void success_cb(pa_context*,int ok,void* arg) noexcept {
    auto& out=*static_cast<Reply*>(arg);out.ok=ok!=0;out.done=true;
}
struct Pulse {
    std::unique_ptr<pa_mainloop, decltype(&pa_mainloop_free)> loop{pa_mainloop_new(), pa_mainloop_free};
    std::unique_ptr<pa_context, decltype(&pa_context_unref)> ctx{nullptr,pa_context_unref};
    std::optional<Clock::time_point> changed;
    Pulse(){
        if(!loop)throw std::runtime_error("Cannot allocate PulseAudio main loop");
        ctx.reset(pa_context_new(pa_mainloop_get_api(loop.get()),"jes-audio"));
        if(!ctx||pa_context_connect(ctx.get(),nullptr,PA_CONTEXT_NOAUTOSPAWN,nullptr)<0)fail();
        const auto deadline=Clock::now()+5s;
        while(pa_context_get_state(ctx.get())!=PA_CONTEXT_READY) {
            if(!PA_CONTEXT_IS_GOOD(pa_context_get_state(ctx.get())))fail();
            iteration(deadline);
        }
    }
    void fail()const {throw std::runtime_error(ctx?pa_strerror(pa_context_errno(ctx.get())):"Cannot open PulseAudio connection");}
    void cycle(int timeout_us) {
        if(pa_mainloop_prepare(loop.get(),timeout_us)<0 ||
           pa_mainloop_poll(loop.get())<0 || pa_mainloop_dispatch(loop.get())<0) fail();
    }
    void iteration(Clock::time_point deadline) {
        const auto remaining=std::chrono::ceil<std::chrono::microseconds>(deadline-Clock::now()).count();
        if(remaining<=0)throw std::runtime_error("PulseAudio request timed out");
        cycle(int(remaining));
    }
    void sync(pa_operation* operation,const Reply& reply) {
        if(!operation)fail();
        std::unique_ptr<pa_operation,decltype(&pa_operation_unref)> op(operation,pa_operation_unref);
        const auto deadline=Clock::now()+5s;
        try {
            while(!reply.done && pa_operation_get_state(op.get())==PA_OPERATION_RUNNING) {
                if(pa_context_get_state(ctx.get())!=PA_CONTEXT_READY)fail();
                iteration(deadline);
            }
            if(!reply.done||!reply.ok)fail();
        } catch(...) {pa_operation_cancel(op.get());throw;}
    }
    Json list(std::string_view name) {
        List x;
        if(name=="sinks")sync(pa_context_get_sink_info_list(ctx.get(),collect_cb<pa_sink_info>,&x),x);
        else if(name=="sources")sync(pa_context_get_source_info_list(ctx.get(),collect_cb<pa_source_info>,&x),x);
        else sync(pa_context_get_card_info_list(ctx.get(),collect_cb<pa_card_info>,&x),x);
        return x.rows;
    }
    Json collect(){
        Json sinks=list("sinks"),sources=list("sources"),cards=list("cards");
        Server server;
        sync(pa_context_get_server_info(ctx.get(),server_cb,&server),server);
        for(auto& d:sinks)d["default"]=d["name"]==server.sink;
        for(auto& d:sources)d["default"]=d["name"]==server.source;
        return {{"default_sink",server.sink},{"default_source",server.source},{"sinks",std::move(sinks)},
                {"sources",std::move(sources)},{"cards",std::move(cards)}};
    }
    static void event(pa_context*,pa_subscription_event_type_t,uint32_t,void* arg) noexcept {
        auto& self=*static_cast<Pulse*>(arg);
        if(!self.changed)self.changed=Clock::now()+200ms;
    }
    void listen(){
        Reply x;
        pa_context_set_subscribe_callback(ctx.get(),event,this);
        constexpr auto mask=pa_subscription_mask_t(PA_SUBSCRIPTION_MASK_SINK|PA_SUBSCRIPTION_MASK_SOURCE|
                                                  PA_SUBSCRIPTION_MASK_CARD|PA_SUBSCRIPTION_MASK_SERVER);
        sync(pa_context_subscribe(ctx.get(),mask,success_cb,&x),x);
        auto last=collect();
        emit(last);
        while(pa_context_get_state(ctx.get())==PA_CONTEXT_READY) {
            if(changed&&Clock::now()+1ms>=*changed) {
                changed.reset();
                auto now=collect();
                if(now!=last){emit(now);last=std::move(now);}
            }
            if (!changed) cycle(-1); // Sleep until a server event, with no idle polling.
            else if (Clock::now()+1ms<*changed) iteration(*changed);
        }
    }
    static std::optional<uint32_t> index(std::string_view s){
        uint32_t v{};
        auto [p,e]=std::from_chars(s.data(),s.data()+s.size(),v);
        if(e==std::errc{}&&p==s.end()&&v!=PA_INVALID_INDEX)return v;
        return std::nullopt;
    }
    void change(const char* name,bool source,std::optional<int> volume) {
        Device d;
        const auto id=index(name);
        if(source)sync(id?pa_context_get_source_info_by_index(ctx.get(),*id,inspect_cb<pa_source_info>,&d):
                          pa_context_get_source_info_by_name(ctx.get(),name,inspect_cb<pa_source_info>,&d),d);
        else sync(id?pa_context_get_sink_info_by_index(ctx.get(),*id,inspect_cb<pa_sink_info>,&d):
                      pa_context_get_sink_info_by_name(ctx.get(),name,inspect_cb<pa_sink_info>,&d),d);
        Reply r;
        if(volume) {
            pa_cvolume_set(&d.volume,d.volume.channels,pa_volume_t((uint64_t(*volume)*PA_VOLUME_NORM+50)/100));
            if(source)sync(id?pa_context_set_source_volume_by_index(ctx.get(),*id,&d.volume,success_cb,&r):
                              pa_context_set_source_volume_by_name(ctx.get(),name,&d.volume,success_cb,&r),r);
            else sync(id?pa_context_set_sink_volume_by_index(ctx.get(),*id,&d.volume,success_cb,&r):
                          pa_context_set_sink_volume_by_name(ctx.get(),name,&d.volume,success_cb,&r),r);
        } else if(source)sync(id?pa_context_set_source_mute_by_index(ctx.get(),*id,!d.mute,success_cb,&r):
                                 pa_context_set_source_mute_by_name(ctx.get(),name,!d.mute,success_cb,&r),r);
        else sync(id?pa_context_set_sink_mute_by_index(ctx.get(),*id,!d.mute,success_cb,&r):
                      pa_context_set_sink_mute_by_name(ctx.get(),name,!d.mute,success_cb,&r),r);
    }
};
}
int main(int argc,char** argv){
    if(argc<2){std::cerr<<"usage: jes-audio <status|listen|sinks|sources|cards|set-default|set-volume|toggle-mute|set-profile> ...\n";return 2;}
    const std::string_view cmd=argv[1];
    const bool list=cmd=="sinks"||cmd=="sources"||cmd=="cards";
    const int args=(cmd=="set-default"||cmd=="toggle-mute")?3:(cmd=="set-volume"||cmd=="set-profile")?4:2;
    if(cmd!="status"&&cmd!="listen"&&!list&&args==2){std::cerr<<"jes-audio: unknown command: "<<cmd<<'\n';return 2;}
    if(argc<args){emit({{"error","Missing audio helper argument"}});return 1;}
    try {
        std::optional<int> volume;
        if(cmd=="set-volume") {
            int v{};
            auto end=argv[3]+std::char_traits<char>::length(argv[3]);
            auto [p,e]=std::from_chars(argv[3],end,v);
            if(e!=std::errc{}||p!=end)throw std::runtime_error("Invalid volume percentage");
            volume=std::clamp(v,0,100);
        }
        Pulse pulse;
        if(cmd=="listen")pulse.listen();
        else if(cmd=="status")emit(pulse.collect());
        else if(list)emit(pulse.list(cmd));
        else {
            Reply result;
            if(cmd=="set-default")pulse.sync(pa_context_set_default_sink(pulse.ctx.get(),argv[2],success_cb,&result),result);
            else if(cmd=="set-profile") {
                const auto id=Pulse::index(argv[2]);
                pulse.sync(id?pa_context_set_card_profile_by_index(pulse.ctx.get(),*id,argv[3],success_cb,&result):
                              pa_context_set_card_profile_by_name(pulse.ctx.get(),argv[2],argv[3],success_cb,&result),result);
            } else pulse.change(argv[2],argc>args&&std::string_view(argv[args])=="source",volume);
            emit({{"status","ok"}});
        }
        return 0;
    } catch(const std::exception& e){emit({{"error",e.what()}});return 1;}
}
