#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string_view>
#include <nlohmann/json.hpp>
#include "bar/plugin_popup_icon.hpp"
#include <optional>
#include <string>
#include <vector>

namespace JES::plugin_popup {
enum class Action : std::uint8_t { click=1, right_click=2, scroll=4, middle_click=8 };
inline std::string_view action_name(Action action) {
    switch(action) {
    case Action::click: return "click";
    case Action::right_click: return "right_click";
    case Action::scroll: return "scroll";
    case Action::middle_click: return "middle_click";
    }
    return {};
}
struct Item {
    std::string id,label,icon;
    std::optional<vw::Bitmap> bitmap;
    std::uint8_t actions=0;
    bool allows(Action action) const { return (actions & static_cast<std::uint8_t>(action))!=0; }
    bool operator==(const Item& rhs) const {
        return id==rhs.id && label==rhs.label && icon==rhs.icon &&
               actions==rhs.actions && plugin_popup_icon::equal(bitmap,rhs.bitmap);
    }
};
struct Card {
    std::string title;
    std::vector<std::string> lines;
    std::vector<Item> items;
    bool operator==(const Card&) const = default;
};

inline bool safe_text(std::string_view value, std::size_t limit) {
    return !value.empty() && value.size()<=limit &&
        std::ranges::none_of(value,[](unsigned char c){ return c<32 || c==127; });
}
inline bool token(std::string_view id) {
    return !id.empty() && id.size()<=40 &&
        std::ranges::all_of(id,[](unsigned char c){
            return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_' || c=='-';
        });
}
inline std::optional<Card> parse(const nlohmann::json& j) {
    if(!j.is_object() || j.size()<2 || j.size()>3) return {};
    for(auto at=j.begin();at!=j.end();++at)
        if(at.key()!="title"&&at.key()!="lines"&&at.key()!="items")return {};
    const auto title=j.find("title"), lines=j.find("lines");
    if(title==j.end() || !title->is_string() || lines==j.end() ||
       !lines->is_array() || lines->size()>6) return {};
    Card card{.title=title->get<std::string>()};
    if(!safe_text(card.title,96)) return {};
    for(const auto& line : *lines) {
        if(!line.is_string() || !safe_text(line.get_ref<const std::string&>(),160)) return {};
        card.lines.push_back(line.get<std::string>());
    }
    if(const auto rows=j.find("items");rows!=j.end()) {
        if(!rows->is_array()||rows->size()>8)return {};
        std::set<std::string> ids;
        for(const auto& row:*rows) {
            if(!row.is_object()||row.size()<2||row.size()>4)return {};
            for(auto at=row.begin();at!=row.end();++at)
                if(at.key()!="id"&&at.key()!="label"&&at.key()!="icon"&&at.key()!="actions")return {};
            const auto id=row.find("id"),label=row.find("label");
            if(id==row.end()||!id->is_string()||label==row.end()||!label->is_string())return {};
            Item item{.id=id->get<std::string>(),.label=label->get<std::string>()};
            if(!token(item.id)||!safe_text(item.label,160)||!ids.insert(item.id).second)return {};
            if(const auto icon=row.find("icon");icon!=row.end()) {
                if(icon->is_string()&&safe_text(icon->get_ref<const std::string&>(),24))item.icon=icon->get<std::string>();
                else if(auto bitmap=plugin_popup_icon::parse(*icon)) {
                    item.bitmap=std::move(*bitmap);
                } else return {};
            }
            if(const auto actions=row.find("actions");actions!=row.end()) {
                if(!actions->is_array()||actions->size()>4)return {};
                for(const auto& act:*actions) {
                    if(!act.is_string())return {};
                    const auto& value=act.get_ref<const std::string&>();
                    const auto action=value=="click"?Action::click:value=="right_click"?Action::right_click:
                        value=="scroll"?Action::scroll:value=="middle_click"?Action::middle_click:static_cast<Action>(0);
                    if(!static_cast<std::uint8_t>(action)||item.allows(action))return {};
                    item.actions|=static_cast<std::uint8_t>(action);
                }
            }
            card.items.push_back(std::move(item));
        }
    }
    return card;
}

// Only the package manifest may describe this viewport. Live feeds are not
// allowed to redirect it to another file or to change its surface geometry.
struct FacetSpec {
    std::string source,view,title;
    float width=300,height=190;
};
inline std::optional<FacetSpec> facet_spec(const nlohmann::json& j) {
    if(!j.is_object() || !j.contains("source") || !j.contains("view")) return {};
    for(auto at=j.begin();at!=j.end();++at)
        if(at.key()!="source" && at.key()!="view" && at.key()!="title" &&
           at.key()!="width" && at.key()!="height") return {};
    const auto text=[&](const char* key)->std::string {
        const auto at=j.find(key);
        return at!=j.end() && at->is_string()?at->get<std::string>():std::string{};
    };
    const auto file_token=[](std::string_view value) {
        return !value.empty() && value.size()<=80 && value!="." && value!=".." &&
            value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==value.npos;
    };
    FacetSpec spec{.source=text("source"),.view=text("view"),.title=text("title")};
    if(!file_token(spec.source)||!spec.source.ends_with(".facet")||
       !file_token(spec.view)||(j.contains("title")&&!safe_text(spec.title,96)))return {};
    const auto size=[&](const char* key,float& value,int low,int high) {
        const auto at=j.find(key);
        if(at==j.end())return true;
        if(!at->is_number_integer()||at->get<double>()<low||at->get<double>()>high)return false;
        value=at->get<float>();
        return true;
    };
    if(!size("width",spec.width,144,480)||!size("height",spec.height,96,400))return {};
    return spec;
}

struct Rect { float x=0,y=0,w=0,h=0; };
enum class Edge {top,bottom,left,right};

// Clamp to the available side of the anchor rather than letting an
// oversized panel overlap the bar itself. Coordinates remain host-owned.
inline std::optional<Rect> facet_viewport(Rect anchor,Edge edge,float sw,float sh,float gap,
                                          const FacetSpec& spec) {
    if(!std::isfinite(sw)||!std::isfinite(sh)||!std::isfinite(gap)||gap<0) return {};
    float w=sw-2*gap,h=sh-2*gap;
    switch(edge) {
    case Edge::left:   w=std::min(w,sw-anchor.x-anchor.w-gap);break;
    case Edge::right:  w=std::min(w,anchor.x-gap);break;
    case Edge::top:    h=std::min(h,sh-anchor.y-anchor.h-gap);break;
    case Edge::bottom: h=std::min(h,anchor.y-gap);break;
    }
    w=std::floor(std::min(w,spec.width));h=std::floor(std::min(h,spec.height));
    if(w<1||h<1)return {};
    return Rect{0,0,w,h};
}


// Preserve the clicked widget center along the rail. Along the perpendicular
// axis, the popup must clear the full rail plate, not just its inset button.
inline Rect to_inner_rail_edge(Rect anchor,Rect rail,Edge edge) {
    switch(edge) {
    case Edge::top: anchor.h=std::max(anchor.h,rail.y+rail.h-anchor.y); break;
    case Edge::bottom:
        if(rail.y<anchor.y){anchor.h+=anchor.y-rail.y;anchor.y=rail.y;} break;
    case Edge::left: anchor.w=std::max(anchor.w,rail.x+rail.w-anchor.x); break;
    case Edge::right:
        if(rail.x<anchor.x){anchor.w+=anchor.x-rail.x;anchor.x=rail.x;} break;
    }
    return anchor;
}

inline std::optional<Rect> place(Rect anchor, Edge edge, float sw,float sh,float w,float h,float gap) {
    if(anchor.w<=1||anchor.h<=1||sw<=0||sh<=0||gap<0||anchor.x<0||anchor.y<0||
       anchor.x+anchor.w>sw+.01f||anchor.y+anchor.h>sh+.01f) return {};
    const bool side=edge==Edge::left||edge==Edge::right;
    w=std::min(w,sw-2*gap);
    h=std::min(h,sh-2*gap);
    if(w<1||h<1) return {};
    const auto x=side?(edge==Edge::left?anchor.x+anchor.w+gap:anchor.x-gap-w):
        std::clamp(anchor.x+(anchor.w-w)/2,gap,sw-gap-w);
    const auto y=side?std::clamp(anchor.y+(anchor.h-h)/2,gap,sh-gap-h):
        (edge==Edge::top?anchor.y+anchor.h+gap:anchor.y-gap-h);
    if(x<0||y<0||x+w>sw+.01f||y+h>sh+.01f) return {};
    return Rect{x,y,w,h};
}
}
