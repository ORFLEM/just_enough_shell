#pragma once

#include "dycon/catalog.hpp"
#include <vw/facet_runtime.hpp>
#include <algorithm>
#include <cmath>
#include <vector>
#include <memory>

namespace JES::plugin_dycon {

inline facet::Value catalog_groups() {
    struct Group {
        std::string_view category;
        facet::Value::List icons;
    };
    std::vector<Group> groups;
    for(const auto& icon:dycon::catalog) {
        auto group=std::find_if(groups.begin(),groups.end(),[&](const auto& g) {
            return g.category==icon.category;
        });
        if(group==groups.end()) group=groups.insert(groups.end(),{icon.category,{}});
        group->icons.emplace_back(facet::Value::Object{
            {"index",group->icons.size()},{"name",icon.name},{"partner",icon.partner},
            {"motion",dycon::catalog_self_preview(icon.glyph)}});
    }
    auto& previews=groups.emplace_back(Group{"Transitions",{}}).icons;
    const auto name=[](dycon::Glyph glyph) {
        const auto found=std::find_if(dycon::catalog.begin(),dycon::catalog.end(),
                                     [&](const auto& icon) { return icon.glyph==glyph; });
        return found==dycon::catalog.end()?std::string_view{}:found->name;
    };
    for(const auto& pair:dycon::catalog_transitions) {
        const auto from=name(pair.from),to=name(pair.to);
        if(!from.empty() && !to.empty()) previews.emplace_back(facet::Value::Object{
            {"index",previews.size()},{"name",from},{"partner",to},{"motion",false}});
    }
    facet::Value::List list;
    for(auto& group:groups) list.emplace_back(facet::Value::Object{
        {"index",list.size()},{"name",group.category},{"icons",std::move(group.icons)}});
    return list;
}

// Name-only catalog export. This does not expose host actions or device state.
inline void attach_catalog(facet::Plugin& plugin) {
    struct State { std::size_t group=0,page=0; };
    static const auto groups=catalog_groups();
    const auto state=std::make_shared<State>();
    const auto position=[](facet::Arguments args, std::size_t max) -> std::size_t {
        if(args.empty() || !args.front().is_number()) return max;
        const auto n=args.front().number();
        return n>=0 && n<double(max) && std::floor(n)==n ? std::size_t(n) : max;
    };
    plugin.set("dyconCatalog",groups).set("dyconCatalogView",facet::Value::Object{
        {"current",[state](facet::Arguments) {
            return facet::Value::Object{{"group",state->group},{"page",state->page}};
        }},
        {"select",[state,position](facet::Arguments args) -> facet::Value {
            if(const auto group=position(args,groups.list().size());group<groups.list().size()
                && group!=state->group) *state={group,0};
            return {};
        }},
        {"page",[state,position](facet::Arguments args) -> facet::Value {
            const auto max=groups.list()[state->group]["icons"].list().size();
            if(const auto page=position(args,max);page<max) state->page=page;
            return {};
        }}
    });
}

}
