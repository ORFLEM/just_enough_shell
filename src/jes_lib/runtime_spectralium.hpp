#pragma once
#include "jes_lib/jes_components.hpp"
#include <vw/facet_runtime.hpp>
#include <nlohmann/json.hpp>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <utility>
namespace JES {
struct RuntimeSpectralium {
    static facet::Value settings(const nlohmann::json& j, unsigned depth=0) {
        if (depth>4) return {};
        if (j.is_null()) return {};
        if (j.is_boolean()) return j.get<bool>();
        if (j.is_number()) {
            const auto v=j.get<double>();
            return std::isfinite(v) ? facet::Value(v) : facet::Value{};
        }
        if (j.is_string()) {
            const auto& text=j.get_ref<const std::string&>();
            return text.size()<=512 ? facet::Value(text) : facet::Value{};
        }
        if (j.is_array()) {
            facet::Value::List list;
            for (const auto& member:j) {
                if (list.size()==32) break;
                list.push_back(settings(member,depth+1));
            }
            return list;
        }
        facet::Value::Object entries;
        if (j.is_object()) for (auto i=j.begin();i!=j.end();++i) {
            if (entries.size()==32) break;
            if (i.key().size()<=120) entries.emplace(i.key(),settings(i.value(),depth+1));
        }
        return entries;
    }


    static float num(const facet::Value& v, float def, float lo = -4096, float hi = 4096) {
        if (v.is_null()) return def;
        const auto value = v.number();
        if (!std::isfinite(value)) throw std::runtime_error("non-finite Spectralium number");
        return static_cast<float>(std::clamp(value, double(lo), double(hi)));
    }
    static std::string str(const facet::Value& v, std::string def = {}) {
        if (v.is_null()) return def;
        return v.text();
    }
    static std::string color(const facet::Value& v, std::string fallback) {
        if (!v.is_color()) return str(v,std::move(fallback));
        const auto& c=v.color();
        const auto ch=[](float f){ return static_cast<unsigned>(std::lround(255*std::clamp(f,0.f,1.f))); };
        std::array<char,8> buffer{};
        std::snprintf(buffer.data(),buffer.size(),"#%02X%02X%02X",ch(c[0]),ch(c[1]),ch(c[2]));
        return buffer.data();
    }
    static bool flag(const facet::Value& v, bool def = false) { return v.is_null() ? def : v.boolean(); }
    static vw::Placement place(const facet::Value& p,float limit=4096.f) {
        const auto& v = p["place"];
        return {.x = num(v["x"],0,-limit,limit), .y = num(v["y"],0,-limit,limit)};
    }
    static bool callback(const facet::Value& value) {
        if (value.is_null()) return false;
        if (!value.is_function()) throw std::runtime_error("Spectralium handler is not callable");
        return true;
    }
    static std::function<void()> click(const facet::Value& fn) {
        if (!callback(fn)) return {};
        return [fn] { fn(facet::Arguments{}); };
    }
    static vw::ScrollHandler scroll(const facet::Value& fn) {
        if (!callback(fn)) return {};
        return [fn](const vw::ScrollEvent& e) {
            const std::array<facet::Value, 1> args{facet::Value::Object{{"x", e.x}, {"y", e.y}, {"delta", e.delta}}};
            fn(args);
        };
    }
    static vw::HoverHandler hover(const facet::Value& fn) {
        if (!callback(fn)) return {};
        return [fn](bool in) { const std::array<facet::Value, 1> args{in}; fn(args); };
    }
    template<int Limit=4096,class Registry>
    static void attach(Registry& p, std::string prefix) {
        p.component("JES.spectralium.Rectangle", [](vw::Ui& ui, const facet::Value& v, const facet::Children& children) {
            spectralium::RectangleProps p;
            p.place = place(v,Limit); p.color = color(v["color"], "bg2");
            p.width = num(v["width"],100,1,Limit); p.height = num(v["height"],100,1,Limit);
            p.opacity = num(v["opacity"], -1, -1, 1); p.radius = num(v["radius"], -1,-1,256);
            p.depth = num(v["depth"], -1,-1,12); p.center_children = flag(v["center_children"]);
            p.on_scroll = scroll(v["on_scroll"]); p.on_scroll_x = scroll(v["on_scroll_x"]);
            p.on_hover = hover(v["on_hover"]);
            return spectralium::Rectangle(ui, p, children);
        });
        p.component("JES.spectralium.Text", [](vw::Ui& ui, const facet::Value& v, const facet::Children&) {
            spectralium::TextProps p;
            p.place = place(v,Limit); p.text = str(v["text"], str(v["value"]));
            p.color = color(v["color"], "font"); p.role = str(v["role"], "body");
            p.size = num(v["size"], -1, -1, 128); p.bold = flag(v["bold"]); p.icon_font = flag(v["icon_font"]);
            p.width = num(v["width"],0,0,Limit); p.max_width = num(v["max_width"],0,0,Limit);
            p.max_lines = static_cast<int>(num(v["max_lines"], 0,0,100));
            p.align = str(v["align"], "start"); p.font = str(v["font"]);
            return spectralium::Text(ui, p);
        });
        p.component("JES.spectralium.Button", [prefix](vw::Ui& ui, const facet::Value& v, const facet::Children& children) {
            spectralium::ButtonProps p;
            p.place = place(v,Limit); p.label = str(v["label"]); p.id = str(v["tag"], str(v["key"]));
            if (!p.id.empty()) p.id = prefix + p.id;
            p.color = color(v["color"], ""); p.variant = str(v["variant"], "basic");
            p.width = num(v["width"],120,1,Limit); p.height = num(v["height"],24,1,Limit);
            p.radius = num(v["radius"], -1,-1,256); p.depth = num(v["depth"], -1,-1,12);
            p.on_click = click(v["on_click"]); p.on_right_click = click(v["on_right_click"]);
            p.on_middle_click = click(v["on_middle_click"]); p.on_scroll = scroll(v["on_scroll"]);
            p.on_hover = hover(v["on_hover"]);
            p.hover_inset_left = num(v["hover_inset_left"], -1,-1,256);
            p.hover_inset_right = num(v["hover_inset_right"], -1,-1,256);
            return spectralium::Button(ui, p, children);
        });
        p.component("JES.spectralium.Clip", [](vw::Ui& ui, const facet::Value& v, const facet::Children& children) {
            spectralium::ClipProps p;
            p.place = place(v,Limit); p.width = num(v["width"],100,1,Limit); p.height = num(v["height"],100,1,Limit);
            p.radius = num(v["radius"],-1,-1,256); p.depth = num(v["depth"],-1,-1,12);
            return spectralium::Clip(ui, p, children);
        });
    }
};
}
