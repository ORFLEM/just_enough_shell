#pragma once
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// The exported catalog is metadata only. The existing media walk remains
// authoritative for paths, file types and selection.
namespace JES::wall_catalog {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using Words = std::vector<std::u32string>;
inline Words words(std::string_view s) {
    Words out;
    std::u32string w;
    for (std::size_t i=0; i<s.size();) {
        auto c=static_cast<unsigned char>(s[i++]);
        unsigned cp=c;
        if ((c==0xd0 || c==0xd1) && i<s.size() &&
            (static_cast<unsigned char>(s[i])&0xc0)==0x80)
            cp=((c&31)<<6)|(static_cast<unsigned char>(s[i++])&63);
        if ('A'<=cp && cp<='Z') cp+=32;
        if (0x410<=cp && cp<=0x42f) cp+=32;
        if (cp==0x401 || cp==0x451) cp=0x435;
        if (('a'<=cp && cp<='z') || ('0'<=cp && cp<='9') || (0x430<=cp && cp<=0x44f))
            w.push_back(cp);
        else if (!w.empty()) { out.push_back(std::move(w)); w.clear(); }
    }
    if (!w.empty()) out.push_back(std::move(w));
    return out;
}
inline bool hidden_path(const fs::path& p) {
    return std::ranges::any_of(p, [](const auto& x){ return x==".anime"; });
}
inline constexpr std::array<std::string_view,5> theme_types{"duo","foggy_mono","mono","mono_accent","color"};
inline bool valid_theme(std::string_view value) {
    return std::ranges::find(theme_types,value)!=theme_types.end();
}
inline bool video_file(const fs::path& path) {
    auto ext=path.extension().string();
    for(auto& c:ext) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext==".mp4" || ext==".webm" || ext==".mkv";
}
inline std::string theme_kind(std::string_view value) {
    if (valid_theme(value)) return std::string(value);
    const auto w=words(value);
    if(w==Words{U"mono"} || w==Words{U"моно"})
        return value.find('+') == value.npos ? "mono" : "mono_accent";
    if(w==Words{U"mono",U"accent"} || w==Words{U"mono",U"plus"} ||
       w==Words{U"моно",U"акцент"} || w==Words{U"моно",U"плюс"}) return "mono_accent";
    if(w==Words{U"foggy"} || w==Words{U"fog"} || w==Words{U"foggy",U"mono"} ||
       w==Words{U"туман"} || w==Words{U"туманный"}) return "foggy_mono";
    if(w==Words{U"duo"} || w==Words{U"дуо"}) return "duo";
    if(w==Words{U"color"} || w==Words{U"colour"} || w==Words{U"цвет"}) return "color";
    return {};
}
inline bool directory_matches(const fs::path& path, std::string_view term) {
    const auto parts=words(path.parent_path().string());
    const auto query=words(term);
    if(query.empty()) return term.empty() || path.parent_path().string().find(term)!=std::string::npos;
    return std::search(parts.begin(),parts.end(),query.begin(),query.end(),
        [](const auto& part,const auto& query_part){return part.find(query_part)!=std::u32string::npos;})!=parts.end();
}
inline bool near(std::u32string_view a, std::u32string_view b) {
    if (a.size()>b.size()) return near(b,a);
    if (a.size()<4 || b.size()>a.size()+1) return false;
    auto i=std::size_t{};
    while(i<a.size() && a[i]==b[i]) ++i;
    if (i==a.size()) return true; // one insertion at the end
    if (a.size()!=b.size()) return a.substr(i)==b.substr(i+1);
    if (a.substr(i+1)==b.substr(i+1)) return true;
    return i+1<a.size() && a[i]==b[i+1] && a[i+1]==b[i] && a.substr(i+2)==b.substr(i+2);
}
inline std::vector<std::u32string_view> aliases(std::u32string_view word) {
    for (const auto& group : {
        std::initializer_list<std::u32string_view>{U"тачка",U"машина",U"автомобиль",U"car"},
        {U"дождь",U"дождя",U"дождем",U"rain"},
        {U"закат",U"sunset"}, {U"самолет",U"plane",U"airplane"},
        {U"кит",U"whale"}, {U"город",U"city"}, {U"природа",U"nature"},
        {U"небо",U"sky"}, {U"космос",U"space"}, {U"лес",U"forest"},
        {U"горы",U"mountains"}, {U"озеро",U"lake"}, {U"снег",U"snow"}})
        if (std::ranges::find(group,word)!=group.end()) return {group.begin(),group.end()};
    return {word};
}
inline int quality(std::u32string_view needle, std::u32string_view word, bool fuzzy) {
    if (needle==word) return 7;
    if (needle.size()>=3 && word.starts_with(needle)) return 5;
    if (!fuzzy) return 0;
    for (auto alias : aliases(needle)) if (alias==word || (alias.size()>=3 && word.starts_with(alias))) return 5;
    return near(needle,word) ? 2 : 0;
}
struct Meta {
    std::string category="review";
    Words tags, description;
    bool review=false;
};
struct Catalog {
    std::unordered_set<std::string> owner_non_anime;
    bool ready=false;
    std::unordered_set<std::string> private_paths;
    std::unordered_map<std::string,Meta> entries, anime_entries, video_entries;
    std::unordered_map<std::string,std::string> themes, video_themes;
    std::unordered_map<std::string,Meta> video_anime_entries;
    std::unordered_set<std::string> video_denied;
    bool video_guarded=false;
};
inline std::string str(const Json& j, const char* key) {
    if (!j.is_object()) return {};
    auto it=j.find(key);
    return it!=j.end() && it->is_string() ? it->get<std::string>() : std::string{};
}
inline bool flag(const Json& j, const char* key) {
    if (!j.is_object()) return false;
    auto it=j.find(key);
    return it!=j.end() && it->is_boolean() && it->get<bool>();
}
inline void add(Words& words_out, std::string_view input) {
    auto extra=words(input);
    for(auto& word : extra)
        if(std::ranges::find(words_out,word)==words_out.end()) words_out.push_back(std::move(word));
}
inline void bilingual(Words& out, const Json& j) {
    add(out,str(j,"ru")); add(out,str(j,"en"));
}
using PublicPaths = std::unordered_set<std::string>;
inline PublicPaths load_public(const fs::path& file, const fs::path& root) {
    PublicPaths paths;
    if(file.empty() || !root.is_absolute()) return paths;
    std::error_code ec;
    auto bytes=fs::file_size(file,ec);
    if(ec || !bytes || bytes>4*1024*1024) return paths;
    std::ifstream in(file);
    auto doc=Json::parse(in,nullptr,false);
    if(str(doc,"schema")!="jes-wallpaper-public-v1" || str(doc,"root")!=root.string() ||
       !doc.contains("sources") || !doc["sources"].is_array()) return paths;
    for(const auto& item:doc["sources"]) {
        if(!item.is_string()) return {};
        const auto raw=item.get<std::string>();
        fs::path rel(raw);
        if(rel.empty() || rel.is_absolute() || raw.find(char(0))!=std::string::npos ||
           hidden_path(rel) || std::ranges::any_of(rel,[](const auto& x){return x=="." || x=="..";}))
            return {};
        paths.insert((root/rel).lexically_normal().string());
    }
    return paths;
}
inline bool visible(const Catalog& catalog, const PublicPaths& public_paths,
                    const std::string& path, bool guarded) {
    if(hidden_path(fs::path(path)) || catalog.private_paths.contains(path)) return false;
    if(!guarded) return true;
    return catalog.ready ? catalog.entries.contains(path) : public_paths.contains(path);
}
inline std::unordered_map<std::string,std::string> video_themes(const Json& doc) {
    std::unordered_map<std::string,std::string> result;
    if(!doc.contains("video_rows") || !doc["video_rows"].is_array()) return result;
    for(const auto& row:doc["video_rows"]) {
        auto path=str(row,"source"), kind=str(row,"theme_type");
        const auto p=fs::path(path);
        if(flag(row,"private") || path.find(char(0))!=path.npos || !p.is_absolute() || p!=p.lexically_normal() ||
           hidden_path(p) || !video_file(p) || !valid_theme(kind)) continue;
        result.emplace(std::move(path),std::move(kind));
    }
    return result;
}
inline std::unordered_map<std::string,std::string> load_themes(const fs::path& index, bool video=false) {
    std::unordered_map<std::string,std::string> result;
    std::error_code ec;
    const auto bytes=fs::file_size(index,ec);
    if(ec || !bytes || bytes>32*1024*1024) return result;
    std::ifstream in(index);
    const auto doc=Json::parse(in,nullptr,false);
    if(str(doc,"schema")!="jes-wallpaper-themes-v1" || !doc.contains("rows") || !doc["rows"].is_array()) return result;
    if(video) return video_themes(doc);
    for(const auto& row:doc["rows"]) {
        auto path=str(row,"source"), kind=str(row,"theme_type");
        if(path.find(char(0))!=path.npos || !fs::path(path).is_absolute() || hidden_path(fs::path(path)) ||
           !valid_theme(kind)) continue;
        result.emplace(std::move(path),std::move(kind));
    }
    return result;
}
inline Meta parse_meta(const Json& r) {
    static const std::unordered_map<std::string,std::string> category_ru{
        {"nature","природа"},{"city","город"},{"interior","интерьер"},{"transport","транспорт"},
        {"portrait","портрет"},{"space","космос"},{"abstract","абстракция"},{"minimal","минимализм"},
        {"objects","предметы"},{"review","проверка"},{"anime","аниме"}};
    const auto card=r.find("card");
    Meta m;
    m.review=flag(r,"review") || card==r.end() || !card->is_object();
    if(card!=r.end() && card->is_object()) {
        auto cat=str(*card,"main_tag");
        if(category_ru.contains(cat)) m.category=cat;
        if(auto x=card->find("description");x!=card->end()) bilingual(m.description,*x);
        if(auto x=card->find("visual_clues");x!=card->end() && x->is_array())
            for(const auto& item:*x) bilingual(m.description,item);
        if(auto x=card->find("secondary_tags");x!=card->end() && x->is_array())
            for(const auto& item:*x) bilingual(m.tags,item);
        if(str(*card,"game")=="yes"){add(m.tags,"game");add(m.tags,"игра");}
    }
    add(m.tags,m.category); add(m.tags,category_ru.at(m.category));
    return m;
}
inline std::unordered_map<std::string,Meta> video_entries(const Json& doc) {
    std::unordered_map<std::string,Meta> result;
    if(!doc.contains("video_rows") || !doc["video_rows"].is_array()) return result;
    for(const auto& row:doc["video_rows"]) {
        const auto card=row.find("card");
        if(card==row.end() || !card->is_object() || flag(row,"private")) continue;
        auto raw=str(row,"source");
        const auto p=fs::path(raw);
        if(raw.find(char(0))!=raw.npos || !p.is_absolute() || p!=p.lexically_normal() ||
           hidden_path(p) || !video_file(p)) continue;
        result.emplace(std::move(raw),parse_meta(row));
    }
    return result;
}
inline std::unordered_map<std::string,Meta> load_video_entries(const fs::path& index) {
    std::error_code ec;
    const auto bytes=fs::file_size(index,ec);
    if(ec || !bytes || bytes>32*1024*1024) return {};
    std::ifstream in(index);
    const auto doc=Json::parse(in,nullptr,false);
    return str(doc,"schema")=="jes-wallpaper-themes-v1" ? video_entries(doc) : std::unordered_map<std::string,Meta>{};
}
inline void load_video_visibility(Catalog& out, const Json& doc, bool guarded) {
    out.video_guarded=guarded;
    if(guarded) { out.video_entries.clear(); out.video_themes.clear(); }
    const auto rows=doc.find("video_rows");
    if(rows==doc.end() || !rows->is_array()) return;
    std::unordered_set<std::string> seen;
    for(const auto& row:*rows) {
        auto raw=str(row,"source");
        const auto path=fs::path(raw);
        if(raw.find(char(0))!=raw.npos || !path.is_absolute() ||
           path!=path.lexically_normal() || !video_file(path)) continue;
        const auto card=row.find("card");
        const auto privacy=row.find("private");
        const auto tag=card==row.end() ? std::string{} : str(*card,"main_tag");
        const bool duplicate=!seen.insert(raw).second;
        if(duplicate || tag.empty() || (guarded && (privacy==row.end() || !privacy->is_boolean())) ||
           (tag!="anime" && (flag(row,"private") || hidden_path(path)))) {
            out.video_denied.insert(raw);
            out.video_entries.erase(raw);
            out.video_anime_entries.erase(raw);
            out.video_themes.erase(raw);
            continue;
        }
        if(!guarded) {
            if(tag=="anime") { out.video_denied.insert(raw); out.video_entries.erase(raw); out.video_themes.erase(raw); }
            continue;
        }
        if(tag=="anime") out.video_anime_entries.emplace(raw,parse_meta(row));
        else out.video_entries.emplace(raw,parse_meta(row));
        if(auto theme=str(row,"theme_type"); valid_theme(theme)) out.video_themes.emplace(raw,std::move(theme));
    }
}
inline void load_video_catalog(Catalog& out, const fs::path& path) {
    out.video_entries.clear(); out.video_anime_entries.clear();
    out.video_denied.clear(); out.video_themes.clear();
    out.video_guarded=true; // Explicit config never falls back to an unfiltered walk.
    std::error_code ec;
    const auto bytes=fs::file_size(path,ec);
    if(ec || !bytes || bytes>32*1024*1024) return;
    std::ifstream in(path);
    const auto doc=Json::parse(in,nullptr,false);
    if(str(doc,"schema")=="jes-wallpaper-video-catalog-v1") load_video_visibility(out,doc,true);
}
inline bool video_visible(const Catalog& catalog, const std::string& path, bool anime) {
    if(catalog.video_denied.contains(path) || catalog.private_paths.contains(path)) return false;
    if(catalog.video_guarded) return (anime ? catalog.video_anime_entries : catalog.video_entries).contains(path);
    return !anime && !hidden_path(fs::path(path));
}
inline Catalog load(const fs::path& index, const fs::path& root) {
    Catalog out;
    if (index.empty() || root.empty() || !root.is_absolute()) return out;
    std::error_code ec;
    auto bytes=fs::file_size(index,ec);
    if(ec || !bytes || bytes>32*1024*1024) return out;
    std::ifstream in(index);
    auto doc=Json::parse(in,nullptr,false);
    if(!doc.is_object() || str(doc,"status")!="proposal_only" || !doc.contains("rows") ||
       !doc["rows"].is_array() || doc["rows"].empty()) return out;
    for (const auto& r:doc["rows"]) {
        auto raw=str(r,"source");
        fs::path rel(raw);
        if (rel.empty() || rel.is_absolute() || raw.find('\0')!=std::string::npos ||
            std::ranges::any_of(rel,[](const auto& x){return x==".." || x==".";})) continue;
        auto path=(root/rel).lexically_normal().string();
        auto card=r.find("card");
        const auto tag=card==r.end() ? std::string{} : str(*card,"main_tag");
        const auto override=r.find("owner_anime_override");
        const bool owner_no_anime=override!=r.end() && override->is_boolean() &&
            !override->get<bool>() && !tag.empty() && tag!="anime";
        if(owner_no_anime) {
            out.owner_non_anime.insert(path);
            out.anime_entries.erase(path);
        }
        const bool anime=!out.owner_non_anime.contains(path) && (hidden_path(rel) || tag=="anime");
        const bool locked=!r.contains("private") || !r["private"].is_boolean() || flag(r,"private") ||
            hidden_path(rel) || anime;
        if (locked) { out.private_paths.insert(path); out.entries.erase(path); }
        if (!anime && out.private_paths.contains(path)) continue;
        if (auto type=str(r,"theme_type"); valid_theme(type)) out.themes.insert_or_assign(path,std::move(type));
        auto m=parse_meta(r);
        if(anime) {
            m.category="anime";
            add(m.tags,"anime аниме");
            out.anime_entries.emplace(std::move(path),std::move(m));
        } else out.entries.emplace(std::move(path),std::move(m));
    }
    out.video_themes=video_themes(doc);
    out.video_entries=video_entries(doc);
    load_video_visibility(out,doc,false);
    out.ready=!out.entries.empty() || !out.private_paths.empty();
    return out;
}
inline int score(const Meta& m,const Words& needles,bool description) {
    int score=0, matched=0, available=0;
    for(const auto& n:needles) {
        if(description && (n==U"на" || n==U"в" || n==U"и" || n==U"the" || n==U"of" || n==U"with" || n==U"after" || n==U"после")) continue;
        ++available;
        int best=0;
        for(const auto& w:description?m.description:m.tags) best=std::max(best,quality(n,w,description));
        if(description) for(const auto& w:m.tags) best=std::max(best,std::max(0,quality(n,w,true)-1));
        if(best){++matched;score+=best;}
    }
    if(!available) return 1;
    if(matched<(description ? (available+1)/2 : available)) return 0;
    return matched*12+score;
}
}
