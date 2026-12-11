#pragma once

#include "spectralium_palette.hpp"
#include <toml++/toml.hpp>
#include <nlohmann/json.hpp>
#include <array>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string_view>
#include <unistd.h>
#include <sys/stat.h>

namespace JES::external_themes {
namespace fs = std::filesystem;
using json = nlohmann::json;
using ::spectralium::Rgb;
using ::spectralium::contrast;
using ::spectralium::hex;
enum Role : std::size_t { background1, backgroundAlt1, font, fontDark, accent, accent2, selection, selectionInk, count };
using Colors = std::array<Rgb,count>;
inline constexpr std::array<std::string_view,count> names{"background1","backgroundAlt1","font","fontDark","accent","accent2","selection","selectionInk"};
inline constexpr std::array<std::string_view,6> apps{"foot","zellij","kakoune","btop","helix","cava"};
inline constexpr std::array<std::string_view,6> files{"foot.ini","spectralium.kdl","hex_steel.kak","matugen.theme","matugen.toml","your-theme"};
inline constexpr std::array<std::string_view,6> template_files{"foot.ini","zellij.kdl","kakoune.kak","btop.theme","helix.toml","cava-colors.ini"};
struct Filter {
    double saturation = 1, darkness = 0, lightness = 0, mixing = 0;
};
struct Target {
    std::string id,file;
    bool enabled = true, foot = false;
    Filter filter;
    std::vector<std::string> after_load;
    fs::path source,output;
};
struct Config {
    bool enabled = false;
    std::vector<Target> targets;
    std::vector<std::string> after_publish;
};
inline fs::path config_dir(const fs::path& home) {
    if(const char* x=std::getenv("XDG_CONFIG_HOME");x && *x && fs::path(x).is_absolute())return fs::path(x)/"JES";
    return home/".config/JES";
}
inline bool filename_only(std::string_view value) {
    const fs::path p(value);
    return !value.empty() && value.size()<=128 && value.find(char(0))==value.npos &&
           value!="." && value!=".." && p.filename()==p &&
           value.find_first_of("\\/")==value.npos;
}
inline fs::path path_for(std::string_view value,const fs::path& home,const fs::path& relative) {
    if (value.empty() || value.find(char(0))!=value.npos) throw std::invalid_argument("invalid template path");
    if (value.starts_with("~/")) return (home/value.substr(2)).lexically_normal();
    const fs::path p(value);
    return (p.is_absolute() ? p : relative/p).lexically_normal();
}
inline std::vector<std::string> parse_command(toml::node_view<const toml::node> node) {
    if(const auto command=node.value<std::string>(); command && !command->empty() && command->find(char(0))==command->npos)
        return {"/bin/sh","-c",*command};
    std::vector<std::string> result;
    if(const auto* arr=node.as_array()) for(const auto& item:*arr) {
        const auto arg=item.value<std::string>();
        if(!arg || arg->find(char(0))!=arg->npos)return {};
        result.push_back(*arg);
    }
    if(!result.empty() && result.front().empty())return {};
    return result;
}
inline void parse_target_options(Target& dst,toml::node_view<const toml::node> app) {
    auto number=[](auto node,double fallback,double max){
        const auto v=node.template value<double>().value_or(fallback);
        return std::isfinite(v) ? std::clamp(v,0.,max) : fallback;
    };
    dst.after_load=parse_command(app["after_load"]);
    auto& f=dst.filter;
    f.saturation=number(app["saturation"],1.,2.);
    f.darkness=number(app["darkness"],0.,1.);
    f.lightness=number(app["lightness"],0.,1.);
    f.mixing=number(app["mixing"],0.,1.);
}
inline Config parse(const toml::table& t,const fs::path& home) {
    Config cfg;
    const auto jes=config_dir(home);
    const auto programs=jes/"programs_template";
    const auto registry=jes/"templates.toml";
    std::error_code ec;
    const auto st=fs::status(registry,ec);
    if(ec && ec!=std::errc::no_such_file_or_directory)
        throw std::runtime_error("cannot read templates.toml");
    if(fs::exists(st)) {
        if(!fs::is_regular_file(st) || fs::file_size(registry)>256*1024)
            throw std::runtime_error("invalid templates.toml");
        const auto doc=toml::parse_file(registry.string());
        cfg.enabled=doc["settings"]["enabled"].value_or(true);
        if (!cfg.enabled) return cfg;
        cfg.after_publish=parse_command(doc["settings"]["after_publish"]);
        auto sections=doc["templates"].as_table();
        if(!sections || sections->size()>128) throw std::invalid_argument("expected up to 128 [templates.*] entries");
        std::unordered_set<std::string> files_used;
        std::unordered_set<fs::path> outputs_used;
        for(const auto& [key,entry]:*sections) {
            const toml::node_view<const toml::node> app{entry};
            Target x;
            x.id=key.str();
            if(!filename_only(x.id) || !app.is_table()) throw std::invalid_argument("invalid template id: "+x.id);
            x.enabled=app["enabled"].value_or(true);
            if(!x.enabled)continue;
            const auto source=app["template"].value<std::string>();
            if(!source || source->empty()) throw std::invalid_argument("missing template for: "+x.id);
            x.source=path_for(*source,home,programs);
            const auto type=app["format"].value_or(std::string{"plain"});
            if(type!="plain" && type!="foot") throw std::invalid_argument("unknown template format for: "+x.id);
            x.foot=type=="foot";
            if(const auto out=app["output"].value<std::string>();out && !out->empty())
                x.output=path_for(*out,home,home);
            const auto named=x.output.empty() ? x.source.filename().string() : x.output.filename().string();
            x.file=app["file"].value_or(named);
            if(!filename_only(x.file) || !files_used.insert(x.file).second)
                throw std::invalid_argument("duplicate or invalid output filename: "+x.file);
            if(!x.output.empty() && (!outputs_used.insert(x.output).second || x.output==registry ||
                x.output==jes/"config.toml" || x.output==jes/"wallpaper.toml"))
                throw std::invalid_argument("duplicate or reserved template output: "+x.output.string());
            parse_target_options(x,app);
            cfg.targets.push_back(std::move(x));
        }
        for(const auto& x:cfg.targets) for(const auto& y:cfg.targets)
            if(!x.output.empty() && x.output==y.source) throw std::invalid_argument("output overlaps a template source");
        return cfg;
    }
    cfg.enabled=t["settings"]["user_gen"].value_or(false);
    if(!cfg.enabled)return cfg;
    for(std::size_t i=0;i<apps.size();++i){
        auto app=t["user_gen"][apps[i]];
        Target dst;
        dst.id=apps[i];
        dst.file=files[i];
        dst.foot=i==0;
        dst.enabled=app["enabled"].value_or(i<3);
        if(!dst.enabled)continue;
        dst.source=path_for(app["template"].value_or((programs/template_files[i]).string()),home,jes);
        parse_target_options(dst,app);
        cfg.targets.push_back(std::move(dst));
    }
    return cfg;
}
inline Colors read_colors(const json& palette) {
    Colors out{};
    for(std::size_t i=0;i<count;++i){
        const auto s=palette.at(names[i]).get<std::string>();
        if(s.size()!=7 || s.front()!='#' ||
           s.find_first_not_of("0123456789abcdefABCDEF",1)!=std::string::npos)
            throw std::invalid_argument("invalid Spectralium color");
        const auto n=std::stoul(s.substr(1),nullptr,16);
        out[i]={double((n>>16)&255)/255.,double((n>>8)&255)/255.,double(n&255)/255.};
    }
    return out;
}
inline Rgb blend(Rgb a,Rgb b,double mix){
    return {std::lerp(a.r,b.r,mix),std::lerp(a.g,b.g,mix),std::lerp(a.b,b.b,mix)};
}
inline Rgb ink(Rgb preferred,Rgb bg){
    if(contrast(preferred,bg)>=4.5)return preferred;
    const Rgb black{0,0,0},white{1,1,1};
    return contrast(black,bg)>contrast(white,bg)?black:white;
}
inline Colors filtered(Colors base,const Filter& f){
    if(f.saturation==1 && f.darkness==0 && f.lightness==0 && f.mixing==0)return base;
    auto x=base;
    for(std::size_t i=0;i<count;++i){
        auto rgb=i!=background1?blend(base[i],base[background1],f.mixing):base[i];
        const auto lab=::spectralium::lab(rgb);
        const double l=std::lerp(lab.l*(1.-f.darkness),1.,f.lightness);
        x[i]=::spectralium::tone(l,std::hypot(lab.a,lab.b)*f.saturation,std::atan2(lab.b,lab.a));
    }
    if(contrast(x[font],x[background1])<4.5 || contrast(x[font],x[backgroundAlt1])<4.5){
        const Rgb black{0,0,0},white{1,1,1};
        const auto score=[&](Rgb c){return std::min(contrast(c,x[background1]),contrast(c,x[backgroundAlt1]));};
        x[font]=score(black)>score(white)?black:white;
        if(score(x[font])<4.5){x[backgroundAlt1]=x[background1];x[font]=ink(x[font],x[background1]);}
    }
    x[fontDark]=ink(x[fontDark],x[accent]);
    x[selectionInk]=ink(x[selectionInk],x[selection]);
    return x;
}
inline std::string_view trim(std::string_view s){
    auto a=s.find_first_not_of(" \t\n\r");
    return a==s.npos ? std::string_view{} : s.substr(a,s.find_last_not_of(" \t\n\r")-a+1);
}
inline std::optional<Role> role(std::string_view name){
    for(std::size_t i=0;i<names.size();++i)if(names[i]==name)return Role(i);
    return {};
}
inline Rgb hsl_filter(Rgb x,std::string_view op,double pct){
    const auto lo=std::min({x.r,x.g,x.b}),hi=std::max({x.r,x.g,x.b}),d=hi-lo;
    double l=(lo+hi)/2.,h=0.,sat=d>0.?d/(1.-std::abs(2.*l-1.)):0.;
    if(d>0.){
        if(hi==x.r)h=std::fmod((x.g-x.b)/d+6.,6.);
        else if(hi==x.g)h=(x.b-x.r)/d+2.;
        else h=(x.r-x.g)/d+4.;
    }
    const auto amt=pct*.01;
    if(op=="lighten")l=std::clamp(l+amt,0.,1.);
    else if(op=="darken")l=std::clamp(l-amt,0.,1.);
    else if(op=="set_saturation")sat=std::clamp(amt,0.,1.);
    else if(op=="saturate")sat=std::clamp(sat+amt,0.,1.);
    else if(op=="desaturate")sat=std::clamp(sat-amt,0.,1.);
    else if(op=="set_hue")h=std::fmod(pct,360.)/60.;
    else throw std::invalid_argument("unsupported template filter: "+std::string(op));
    const auto c=(1.-std::abs(2.*l-1.))*sat,m=l-c/2.;
    const auto q=c*(1.-std::abs(std::fmod(h,2.)-1.));
    const Rgb hue=h<1?Rgb{c,q,0}:h<2?Rgb{q,c,0}:h<3?Rgb{0,c,q}:
                  h<4?Rgb{0,q,c}:h<5?Rgb{q,0,c}:Rgb{c,0,q};
    return {hue.r+m,hue.g+m,hue.b+m};
}
inline std::string expand(std::string_view input,const Colors& c,std::string_view wallpaper={}){
    std::string result;
    std::size_t start=0;
    for(;;){
        const auto open=input.find("{{",start);
        result+=input.substr(start,open==input.npos?input.npos:open-start);
        if(open==input.npos)break;
        const auto close=input.find("}}",open+2);
        if(close==input.npos)throw std::invalid_argument("unclosed color placeholder");
        auto expression=trim(input.substr(open+2,close-open-2));
        auto pipe=expression.find('|');
        auto key=trim(expression.substr(0,pipe));
        if(key=="wallpaper.json") {
            if(pipe!=expression.npos)throw std::invalid_argument("wallpaper.json does not take color filters");
            result+=json(std::string(wallpaper)).dump(-1,' ',false,json::error_handler_t::replace);
            start=close+2;
            continue;
        }
        bool stripped=key.ends_with(".hex_stripped");
        if(stripped)key.remove_suffix(13);
        else if(key.ends_with(".hex"))key.remove_suffix(4);
        const auto r=role(key);
        if(!r)throw std::invalid_argument("unknown JES color token: "+std::string(key));
        auto value=c[*r];
        while(pipe!=expression.npos){
            expression.remove_prefix(pipe+1);pipe=expression.find('|');
            auto f=trim(expression.substr(0,pipe));auto colon=f.find(':');
            if(colon==f.npos)throw std::invalid_argument("missing template filter value");
            const auto op=trim(f.substr(0,colon));
            auto args=trim(f.substr(colon+1));
            const auto number=[](std::string_view input,double max){
                const auto arg=std::string(trim(input));
                std::size_t pos=0;const auto n=std::stod(arg,&pos);
                if(pos!=arg.size()||!std::isfinite(n)||n<0.||n>max)throw std::invalid_argument("invalid template filter value");
                return n;
            };
            if(op=="mix"){
                const auto sep=args.find(':');
                if(sep==args.npos)throw std::invalid_argument("mix requires token:percentage");
                const auto token=role(trim(args.substr(0,sep)));
                if(!token)throw std::invalid_argument("unknown JES mix token");
                value=blend(value,c[*token],number(args.substr(sep+1),100.)/100.);
            }else value=hsl_filter(value,op,number(args,op=="set_hue"?360.:100.));
        }
        result+=hex(value).substr(stripped?1:0);
        start=close+2;
    }
    return result;
}
inline std::string read_template(const fs::path& file){
    std::error_code ec;
    if(!fs::is_regular_file(file,ec)||fs::file_size(file,ec)>1024*1024 || ec)
        throw std::invalid_argument("template missing or invalid: "+file.string());
    std::ifstream in(file,std::ios::binary);
    if(!in)throw std::invalid_argument("cannot read template: "+file.string());
    return {std::istreambuf_iterator<char>{in},{}};
}
inline fs::path mode_template(const fs::path& base,bool light) {
    const auto suffix=light ? ".light" : ".dark";
    const auto variant=base.parent_path()/(base.stem().string()+suffix+base.extension().string());
    std::error_code ec;
    // A broken override is an error, not a reason to silently ignore it.
    const auto st=fs::symlink_status(variant,ec);
    if(ec && ec!=std::errc::no_such_file_or_directory)
        throw std::invalid_argument("cannot inspect template override: "+variant.string());
    return st.type()!=fs::file_type::not_found && !ec ? variant : base;
}
struct FootSection { std::size_t begin,end,header_end; std::string_view name; };
inline std::vector<FootSection> foot_sections(std::string_view s) {
    std::vector<FootSection> sections;
    for(std::size_t i=0;i<s.size();) {
        auto e=s.find('\n',i);
        if(e==s.npos)e=s.size();
        const auto text=trim(s.substr(i,e-i));
        if(text.starts_with("[") && text.ends_with("]")) {
            if(!sections.empty())sections.back().end=i;
            sections.push_back({i,s.size(),e,text});
        }
        i=e==s.size() ? e : e+1;
    }
    return sections;
}
inline std::string foot_current(std::string_view active,std::string_view light,std::string_view dark,bool use_light){
    // Separate files may contain one bank, or a common file may contain both.
    // Always install both banks; preserve non-color sections from the active file.
    constexpr auto lite="[colors-light]", dusk="[colors-dark]", common="[colors]";
    const auto bank=[&](std::string_view input,bool is_light) {
        const auto sections=foot_sections(input);
        const auto wanted=is_light ? lite : dusk;
        for(auto name : {wanted,common,is_light ? dusk : lite}) {
            if (const auto it=std::ranges::find(sections,name,&FootSection::name); it!=sections.end())
                return std::string(wanted)+std::string(input.substr(it->header_end,it->end-it->header_end));
        }
        return std::string{};
    };
    const auto l=bank(light,true),d=bank(dark,false);
    if(l.empty()||d.empty())throw std::invalid_argument("Foot template needs a [colors], [colors-light] or [colors-dark] bank");
    std::string result;
    std::size_t pos=0;
    for(const auto& part:foot_sections(active)) {
        if(part.name!=lite && part.name!=dusk && part.name!=common) continue;
        result+=active.substr(pos,part.begin-pos);
        pos=part.end;
    }
    result+=active.substr(pos);
    const auto append=[&](const std::string& data) {
        if(!result.empty() && !result.ends_with('\n')) result+='\n';
        if(!result.empty() && !result.ends_with("\n\n")) result+='\n';
        result+=data;
    };
    append(d);
    append(l);
    const std::string wanted=use_light?"light":"dark";
    std::string section="main";
    bool set_mode=false;
    for(std::size_t at=0;at<result.size();){
        auto end=result.find('\n',at);
        if(end==result.npos)end=result.size();
        const auto line=trim(std::string_view(result).substr(at,end-at));
        if(line.starts_with("[")&&line.ends_with("]"))section=line.substr(1,line.size()-2);
        const auto eq=line.find('=');
        if(section=="main"&&eq!=line.npos&&trim(line.substr(0,eq))=="initial-color-theme"){
            const std::string replacement="initial-color-theme="+wanted;
            result.replace(at,end-at,replacement);
            set_mode=true;break;
        }
        at=end+1;
    }
    if(!set_mode)result="initial-color-theme="+wanted+"\n"+result;
    return result;
}
inline bool save(const fs::path& out,const std::string& data,bool* changed=nullptr,bool keep_mode=false){
    std::error_code ec;
    fs::create_directories(out.parent_path(),ec);
    if(ec)return false;
    if(fs::is_regular_file(out,ec)){
        std::ifstream in(out);
        const std::string before{std::istreambuf_iterator<char>{in},{}};
        if(before==data)return true;
    }
    auto tmp=out.string()+".XXXXXX";
    const int fd=::mkstemp(tmp.data());
    if(fd<0)return false;
    if(keep_mode) {
        struct stat original{};
        if(::stat(out.c_str(),&original)==0 && ::fchmod(fd,original.st_mode & 0777)!=0) {
            ::close(fd); ::unlink(tmp.c_str()); return false;
        }
    }
    std::size_t pos=0;
    while(pos<data.size()){
        const auto n=::write(fd,data.data()+pos,data.size()-pos);
        if(n<0 && errno==EINTR)continue;
        if(n<=0)break;
        pos+=static_cast<std::size_t>(n);
    }
    const bool closed=::close(fd)==0;
    if(closed && pos==data.size() && ::rename(tmp.c_str(),out.c_str())==0){if(changed)*changed=true;return true;}
    ::unlink(tmp.c_str());
    return false;
}
inline bool publish(const fs::path& output,const fs::path& generated,const std::string& data,bool& changed) {
    if(output.empty() || output==generated)return true;
    std::error_code ec;
    const auto st=fs::symlink_status(output,ec);
    if(!ec && fs::is_symlink(st)) {
        auto actual=fs::canonical(output,ec);
        auto own=fs::weakly_canonical(generated);
        // Existing config symlinks used by the first six applications are left alone.
        return !ec && actual==own;
    }
    if(!ec && fs::exists(st) && !fs::is_regular_file(st))return false;
    if(ec && ec!=std::errc::no_such_file_or_directory)return false;
    return save(output,data,&changed,true);
}
template<class Run>
inline bool write(const fs::path& root,const Config& config,const json& light,const json& dark,bool use_light,Run&& run,std::string_view wallpaper={}){
    struct HookState { std::vector<std::string> argv; fs::path path; bool light; };
    static std::unordered_map<std::string,HookState> last_hook;
    static std::optional<HookState> last_publish;
    if(!config.enabled){last_hook.clear();last_publish.reset();return true;}
    const auto l=read_colors(light),d=read_colors(dark);
    std::unordered_set<std::string> configured;
    bool ok=true;
    for(const auto& t:config.targets){
        configured.insert(t.id);
        const auto a=filtered(l,t.filter),b=filtered(d,t.filter);
        try{
            const auto light_source=mode_template(t.source,true), dark_source=mode_template(t.source,false);
            if(!t.output.empty() && (t.output==light_source || t.output==dark_source))
                throw std::invalid_argument("output overlaps its mode template");
            const auto first=read_template(light_source);
            const auto raw_l=expand(first,a,wallpaper), raw_d=expand(light_source==dark_source ? first : read_template(dark_source),b,wallpaper);
            const auto ls=t.foot ? foot_current(raw_l,raw_l,raw_d,true) : raw_l;
            const auto ds=t.foot ? foot_current(raw_d,raw_l,raw_d,false) : raw_d;
            const auto& active=use_light ? ls : ds;
            const auto out=root/"current"/t.file;
            bool changed=false;
            const bool light_ok=save(root/"light"/t.file,ls);
            const bool dark_ok=save(root/"dark"/t.file,ds);
            const bool current_ok=light_ok && dark_ok && save(out,active,&changed) &&
                                 publish(t.output,out,active,changed);
            if(!current_ok)std::cerr<<"[user_gen] "<<t.id<<": cannot publish template output\n";
            ok=current_ok&&ok;
            const auto path=t.output.empty() ? out : t.output;
            const auto old=last_hook.find(t.id);
            if(t.after_load.empty())last_hook.erase(t.id);
            else if(current_ok && (changed || old==last_hook.end() || old->second.argv!=t.after_load ||
                old->second.path!=path || old->second.light!=use_light)){
                auto argv=t.after_load;
                // The command sees only this app's active file and chosen mode.
                argv.insert(argv.begin(),{"env","JES_THEME_FILE="+path.string(),
                    std::string("JES_THEME_MODE=")+(use_light?"light":"dark")});
                run(argv);
                last_hook.insert_or_assign(t.id,HookState{t.after_load,path,use_light});
            }
        }catch(const std::exception& e){
            std::cerr<<"[user_gen] "<<t.id<<": "<<e.what()<<'\n';ok=false;
        }
    }
    std::erase_if(last_hook,[&](const auto& entry){return !configured.contains(entry.first);});
    if(config.after_publish.empty())last_publish.reset();
    else if(ok && !config.targets.empty() &&
            (!last_publish || last_publish->argv!=config.after_publish || last_publish->light!=use_light)) {
        auto argv=config.after_publish;
        argv.insert(argv.begin(),{"env",std::string("JES_THEME_MODE=")+(use_light?"light":"dark")});
        run(argv);
        last_publish=HookState{config.after_publish,{},use_light};
    }
    return ok;
}
}
