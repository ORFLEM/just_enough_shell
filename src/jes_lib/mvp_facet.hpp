#pragma once

#include "jes_lib/runtime_dycon.hpp"
#include "plugin_host/mvp_facet_wire.hpp"

#include <map>
#include <set>

namespace JES::mvp_facet {
using Dispatch=std::function<void(Json)>;

// Only this fixed registry is allowed to create host widgets. Facet source,
// evaluation, and event callback bodies never enter this class or process.
class Replay {
    using Props=RuntimeSpectralium;
    struct Registry {
        std::map<std::string,facet::Component,std::less<>> factories;
        void component(std::string name,facet::Component draw) {
            factories.emplace(std::move(name),std::move(draw));
        }
    };
    Registry registry_;
    std::string scope_;
    std::set<std::string> input_ids_, scroll_ids_;
    std::map<std::string,double> input_revisions_;

    static facet::Value property(const Json& value) {
        if(value.is_boolean()) return value.get<bool>();
        if(value.is_number()) return value.get<double>();
        if(value.is_string()) return value.get_ref<const std::string&>();
        if(value.is_object()) {
            facet::Value::Object result;
            for(auto i=value.begin();i!=value.end();++i) result.emplace(i.key(),property(i.value()));
            return result;
        }
        return {};
    }
    static Json argument(const facet::Value& v) {
        if(v.is_null()) return nullptr;
        if(v.is_bool()) return v.boolean();
        if(v.is_number() && std::isfinite(v.number())) return v.number();
        if(v.is_text()) return v.text();
        if(v.is_object()) {
            auto result=Json::object();
            for(const auto& [key,value]:v.object()) result[key]=argument(value);
            return result;
        }
        throw std::runtime_error("invalid control event argument");
    }
    void check_state_ids(const Json& nodes,std::set<std::string>& input,std::set<std::string>& scroll,
                         std::string_view path) const {
        for(size_t n=0;n<nodes.size();++n) {
            const auto& node=nodes[n];
            const auto& type=node["type"].get_ref<const std::string&>();
            const auto stable=std::string(path)+"."+std::to_string(n);
            if(type=="JES.spectralium.Input" || type=="JES.spectralium.Scroll") {
                const auto key=node["props"].value("tag",stable);
                auto& keys=type=="JES.spectralium.Input"?input:scroll;
                if(!keys.insert(key).second) throw std::runtime_error("duplicate Facet state key");
            }
            check_state_ids(node["children"],input,scroll,stable);
        }
    }
    std::vector<vw::Widget> draw_nodes(vw::Ui& ui,const Json& nodes,const Dispatch& post,
                                       std::string_view path) {
        std::vector<vw::Widget> result;
        result.reserve(nodes.size());
        for(size_t n=0;n<nodes.size();++n) {
            const auto& node=nodes[n];
            const auto& type=node["type"].get_ref<const std::string&>();
            const auto stable=std::string(path)+"."+std::to_string(n);
            facet::Value::Object props;
            for(auto i=node["props"].begin();i!=node["props"].end();++i)
                props.emplace(i.key(),property(i.value()));
            if(type=="JES.spectralium.Input" || type=="JES.spectralium.Scroll")
                props.try_emplace("tag",stable);
            for(auto i=node["events"].begin();i!=node["events"].end();++i) {
                const auto id=i.value().get<size_t>();
                const bool gesture=i.key()=="on_click"||i.key()=="on_submit";
                props.emplace(i.key(),[post,id,gesture](facet::Arguments values)->facet::Value {
                    auto args=Json::array();
                    for(const auto& value:values) args.push_back(argument(value));
                    auto event=Json{{"id",id},{"args",std::move(args)}};
                    if(post && valid_event(event)) {
                        event["gesture"]=gesture;
                        post(std::move(event));
                    }
                    return {};
                });
            }
            const facet::Children children([this,&node,&post,&stable](vw::Ui& child_ui) {
                return draw_nodes(child_ui,node["children"],post,stable);
            },ui);
            result.push_back(registry_.factories.at(type)(ui,facet::Value(std::move(props)),children));
        }
        return result;
    }
public:
    explicit Replay(std::string scope):scope_(std::move(scope)+".") {
        RuntimeSpectralium::attach(registry_,scope_);
        plugin_dycon::Runtime::attach(registry_,scope_);
        registry_.component("JES.spectralium.Input",[this](vw::Ui& ui,const facet::Value& p,
                                                                    const facet::Children&) {
            const auto emit=[](const facet::Value& fn)->std::function<void(const std::string&)> {
                if(!fn.is_function()) return {};
                return [fn](const std::string& text) {
                    const std::array<facet::Value,1> args{text};
                    fn(args);
                };
            };
            const auto tag=Props::str(p["tag"]);
            const auto id=scope_+"input."+tag;
            if(p["reset"].is_number()) {
                const auto revision=p["reset"].number();
                const auto [at,initial]=input_revisions_.try_emplace(tag,revision);
                if(!initial && at->second!=revision) {
                    vw::reset_text_field(id);
                    at->second=revision;
                }
            }
            return spectralium::Input(ui,{
                .id=id,.text=Props::str(p["text"]),
                .placeholder=Props::str(p["placeholder"]),.width=Props::num(p["width"],200.f,1.f),
                .height=Props::num(p["height"],-1.f,-1.f),.radius=Props::num(p["radius"],-1.f,-1.f,256.f),
                .depth=Props::num(p["depth"],-1.f,-1.f,12.f),.flat=Props::flag(p["flat"]),
                .autofocus=Props::flag(p["autofocus"]),.password=Props::flag(p["password"]),
                .multiline=Props::flag(p["multiline"]),
                .max_length=static_cast<size_t>(Props::num(p["max_length"],4096.f,1.f,4096.f)),
                .place=Props::place(p),.on_text_changed=emit(p["on_change"]),.on_submit=emit(p["on_submit"])
            });
        });
        registry_.component("JES.spectralium.Scroll",[prefix=scope_](vw::Ui& ui,const facet::Value& p,
                                                                     const facet::Children& children) {
            const auto rows=children(ui);
            return ui.scrollbox(rows,{
                .id=prefix+"scroll."+Props::str(p["tag"]),.width=Props::num(p["width"],200.f,1.f),
                .height=Props::num(p["height"],100.f,1.f),.gap=Props::num(p["gap"],0.f,0.f,256.f),
                .padding=Props::num(p["padding"],0.f,0.f,256.f),
                .scroll_step=Props::num(p["scroll_step"],40.f,1.f,256.f),
                .radius=Props::num(p["radius"],0.f,0.f,256.f),.place=Props::place(p)
            });
        });
    }
    Replay(const Replay&)=delete;
    Replay& operator=(const Replay&)=delete;
    ~Replay() {
        for(const auto& id:input_ids_) vw::reset_text_field(scope_+"input."+id);
    }

    vw::Widget render(vw::Ui& ui,const Json& nodes,float width,float height,const Dispatch& post={}) {
        if(!valid_nodes(nodes) || !std::isfinite(width) || !std::isfinite(height) ||
           width<1.f || height<1.f || width>4096.f || height>4096.f)
            throw std::runtime_error("invalid Facet frame");
        std::set<std::string> input,scroll;
        check_state_ids(nodes,input,scroll,"root");
        auto next_inputs=input_ids_, next_scroll=scroll_ids_;
        next_inputs.insert(input.begin(),input.end());
        next_scroll.insert(scroll.begin(),scroll.end());
        if(next_inputs.size()>128 || next_scroll.size()>128)
            throw std::runtime_error("Facet state key limit");
        input_ids_=std::move(next_inputs);
        scroll_ids_=std::move(next_scroll);
        const auto children=draw_nodes(ui,nodes,post,"root");
        return ui.stack(children,{.width=width,.height=height,.place={.x=0.f,.y=0.f},.clip=true});
    }
};
}
