#pragma once

#include <nlohmann/json.hpp>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace JES::mvp_facet {
using Json=nlohmann::json;
inline constexpr int viewport_limit=8192;
inline constexpr size_t wire_limit=256*1024, source_limit=64*1024, max_widgets=120, max_events=192;
inline constexpr std::string_view primitive_names[]={
    "JES.spectralium.Rectangle","JES.spectralium.Text","JES.spectralium.Button","JES.spectralium.Clip",
    "JES.spectralium.Input","JES.spectralium.Scroll","JES.dycon.Icon","JES.dycon.Volume","JES.dycon.Preview","JES.spectralium.ScrollBar","JES.spectralium.Slider"
};
inline bool one_of(std::string_view allowed,std::string_view key) {
    for(std::size_t start=0; start<allowed.size();) {
        auto end=allowed.find(' ',start);
        if(allowed.substr(start,end-start)==key) return true;
        if(end==allowed.npos) break;
        start=end+1;
    }
    return false;
}
inline bool bounded_string(const Json& value,size_t limit) {
    if(!value.is_string()) return false;
    const auto& text=value.get_ref<const std::string&>();
    return text.size()<=limit && text.find(char(0))==text.npos;
}
inline bool valid_number(const Json& value,double bound=viewport_limit) {
    if(!value.is_number()) return false;
    const double n=value.get<double>();
    return std::isfinite(n) && std::abs(n)<=bound;
}
inline bool action_name(std::string_view s) {
    return !s.empty() && s.size()<=64 &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==s.npos;
}
inline Json parse_wire(std::string_view bytes) {
    if(bytes.size()>wire_limit) throw std::runtime_error("Facet IPC limit");
    return Json::parse(bytes.begin(),bytes.end(),[](int depth,Json::parse_event_t,Json&) {
        if(depth>32) throw std::runtime_error("Facet IPC depth");
        return true;
    });
}
inline bool valid_data(const Json& value,unsigned depth=0) {
    if(depth>8) return false;
    if(value.is_null() || value.is_boolean()) return true;
    if(value.is_number()) return valid_number(value,9007199254740991.);
    if(value.is_string()) return bounded_string(value,8192);
    if(value.is_array() && value.size()<=128) {
        for(const auto& item:value) if(!valid_data(item,depth+1)) return false;
        return true;
    }
    if(value.is_object() && value.size()<=64) {
        for(auto i=value.begin();i!=value.end();++i)
            if(i.key().size()>96 || i.key().find(char(0))!=i.key().npos || !valid_data(i.value(),depth+1)) return false;
        return true;
    }
    return false;
}
struct Primitive {
    std::string_view numbers, strings, flags, events;
    bool children=false;
};
inline const Primitive* primitive(std::string_view name) {
    static constexpr Primitive rules[]={
        {"width height opacity radius depth","color","center_children","on_scroll on_scroll_x on_hover",true},
        {"size width max_width max_lines","text value color role align","bold icon_font","",false},
        {"width height radius depth hover_inset_left hover_inset_right","tag key label variant color","",
            "on_click on_right_click on_middle_click on_scroll on_hover",true},
        {"width height radius depth","","","",true},
        {"width height radius depth max_length reset","tag text placeholder","flat multiline autofocus password","on_change on_submit",false},
        {"width height padding gap scroll_step radius","tag","follow_end scrollbar","",true},
        {"size progress motion","name color previous time","","",false},
        {"size level","tag color","muted","",false},
        {"size width height icon_y","name tag color partner","","",false},
        {"width height viewport value maximum","","vertical pressed","on_change",false},
        {"width height value radius depth","tag icon","vertical show_percent interactive read_only","on_change",false}
    };
    for(size_t i=0;i<std::size(primitive_names);++i) if(primitive_names[i]==name) return &rules[i];
    return nullptr;
}
inline bool valid_event(const Json& event) {
    return event.is_object() && event.size()==2 && event.contains("id") && event.contains("args") &&
        event["id"].is_number_unsigned() && event["id"].get<size_t>()<max_events &&
        event["args"].is_array() && event["args"].size()<=2 &&
        valid_data(event["args"]) && event["args"].dump().size()<=16*1024;
}
inline bool nodes_ok(const Json& nodes,unsigned depth,size_t& count,std::set<size_t>& ids) {
    if(!nodes.is_array() || depth>12 || nodes.size()>max_widgets) return false;
    for(const auto& node:nodes) {
        if(++count>max_widgets || !node.is_object() || node.size()!=4 || !node.contains("type") ||
           !node.contains("props") || !node.contains("children") || !node.contains("events") ||
           !bounded_string(node["type"],48)) return false;
        const auto* rule=primitive(node["type"].get_ref<const std::string&>());
        if(!rule) return false;
        const auto& props=node["props"];
        const auto& events=node["events"];
        const auto& children=node["children"];
        if(!props.is_object() || props.size()>22 || !events.is_object() || events.size()>6 ||
           !children.is_array() || (!rule->children && !children.empty())) return false;
        for(auto i=props.begin();i!=props.end();++i) {
            const auto& key=i.key();
            const auto& value=i.value();
            if(one_of(rule->numbers,key) && valid_number(value)) continue;
            if(key=="scroll_to_end" && node["type"]=="JES.spectralium.Scroll" &&
               valid_number(value,4294967295.) && value.get<double>()>=0. &&
               std::floor(value.get<double>())==value.get<double>()) continue;
            if(one_of(rule->strings,key) && bounded_string(value,
                one_of("text value label placeholder",key)?4096:96)) continue;
            if(one_of(rule->flags,key) && value.is_boolean()) continue;
            if(key=="place" && value.is_object() && value.size()<=2) {
                bool exact=true;
                for(auto at=value.begin();at!=value.end();++at)
                    if(!one_of("x y",at.key()) || !valid_number(at.value())) exact=false;
                if(exact) continue;
            }
            return false;
        }
        for(auto i=events.begin();i!=events.end();++i) {
            if(!one_of(rule->events,i.key()) || !i.value().is_number_unsigned()) return false;
            const size_t id=i.value().get<size_t>();
            if(id>=max_events || !ids.insert(id).second) return false;
        }
        if(!children.empty() && !nodes_ok(children,depth+1,count,ids)) return false;
    }
    return true;
}
inline bool valid_nodes(const Json& nodes) {
    size_t count=0;
    std::set<size_t> ids;
    return nodes.is_array() && nodes.size()==1 && nodes_ok(nodes,0,count,ids);
}
inline bool valid_reply(const Json& reply) {
    if(!reply.is_object() || reply.size()!=2 || !reply.contains("nodes") ||
       !reply.contains("actions") || !valid_nodes(reply["nodes"])) return false;
    const auto& actions=reply["actions"];
    if(!actions.is_array() || actions.size()>8) return false;
    for(const auto& a:actions) {
        if(!a.is_object() || a.size()!=2 || !a.contains("name") || !a.contains("payload") ||
           !bounded_string(a["name"],64) || !action_name(a["name"].get_ref<const std::string&>()) ||
           !valid_data(a["payload"]) || a["payload"].dump().size()>16*1024) return false;
    }
    return true;
}
}
