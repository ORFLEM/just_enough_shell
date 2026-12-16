#pragma once

#include <algorithm>
#include <chrono>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

#include "bar/plugin_feed.hpp"

namespace JES::plugin_events {
using Clock=std::chrono::steady_clock;
using plugin_bar::Json;

struct Event {
    std::string id, title, body, text;
    std::optional<int> level;
};

inline bool clean(std::string_view v, std::size_t limit) {
    if (v.empty() || v.size()>limit || v.find_first_not_of(' ')==v.npos) return false;
    // UTF-8 is validated by the snapshot JSON parser. Reject control chars and directional
    // controls: data is text, never an escape sequence or a way to impersonate surrounding UI.
    if (std::ranges::any_of(v,[](unsigned char ch){return ch<0x20||ch==0x7f;})) return false;
    if (v.find("\xc2\x85")!=v.npos || v.find("\xe2\x80\xa8")!=v.npos ||
        v.find("\xe2\x80\xa9")!=v.npos) return false;
    constexpr std::string_view restricted[]={
        "\xd8\x9c","\xe2\x80\x8e","\xe2\x80\x8f","\xe2\x80\xaa","\xe2\x80\xab",
        "\xe2\x80\xac","\xe2\x80\xad","\xe2\x80\xae","\xe2\x81\xa6","\xe2\x81\xa7","\xe2\x81\xa8","\xe2\x81\xa9"
    };
    return std::ranges::none_of(restricted,[&](auto bad){return v.find(bad)!=v.npos;});
}

inline std::optional<Event> parse(const Json& snapshot) {
    const auto it=snapshot.find("osd_event");
    if (it==snapshot.end() || !it->is_object()) return {};
    const auto field=[&](const char* key)->std::string {
        const auto x=it->find(key);
        return x!=it->end() && x->is_string()?x->get<std::string>():std::string{};
    };
    Event e{.id=field("id")};
    constexpr std::string_view id_chars="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-";
    if (e.id.empty() || e.id.size()>64 || e.id.find_first_not_of(id_chars)!=e.id.npos) return {};
    if (it->size()==2) {
        if (it->contains("text")) {
            e.text=field("text");
            if (!clean(e.text,80)) return {};
        } else if (const auto v=it->find("value"); v!=it->end() && v->is_number_integer() && *v>=0 && *v<=100) {
            e.level=v->get<int>();
        } else return {};
    } else if (it->size()==3) {
        e.title=field("title");
        e.body=field("body");
        if (!clean(e.title,80) || !clean(e.body,240)) return {};
    } else return {};
    return e;
}

class Inbox {
    struct Seen {
        std::deque<std::string> ids;
        Clock::time_point next{};
        bool insert(std::string_view id) {
            if (std::ranges::find(ids,id)!=ids.end()) return false;
            if (ids.size()>=128) ids.pop_front();
            ids.emplace_back(id);
            return true;
        }
    };
    std::map<std::string,Seen,std::less<>> owners_;
    Clock::time_point next_{};

public:
    bool owns(std::string_view owner) const {return owners_.contains(owner);}
    template<class Read>
    void sync(const std::set<std::string>& owners, Read&& read) {
        std::erase_if(owners_,[&](const auto& pair){return !owners.contains(pair.first);});
        for (const auto& owner:owners) {
            auto [it,new_owner]=owners_.try_emplace(owner);
            // An event already present at start/consent is a baseline, not a notification.
            if (new_owner) if (auto event=parse(read(owner))) it->second.insert(event->id);
        }
    }
    template<class Read,class Show>
    bool refresh(Clock::time_point now,bool quiet,Read&& read,Show&& show) {
        using namespace std::chrono_literals;
        bool changed=false;
        for (auto& [owner,seen]:owners_) {
            const auto event=parse(read(owner));
            if (!event || !seen.insert(event->id) || quiet || now<seen.next || now<next_) continue;
            seen.next=now+3s;
            next_=now+750ms;
            show(owner,*event);
            changed=true;
        }
        return changed;
    }
};
} // namespace JES::plugin_events
