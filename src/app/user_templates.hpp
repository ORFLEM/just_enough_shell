#pragma once

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <cerrno>
#include <cstdlib>
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>
#include <set>
#include <map>
#include <iostream>
#include <optional>
#include <csignal>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <nlohmann/json.hpp>
#include <toml++/toml.hpp>

namespace JES::app::user_templates {
namespace fs = std::filesystem;
inline constexpr size_t max_entries = 128, max_input = 256 * 1024;
struct Result { size_t updated=0, failed=0; };

inline bool safe_name(std::string_view s) {
    return !s.empty() && s.size()<=128 && s.front()!='.' &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")==s.npos;
}
inline bool real_dir(const fs::path& p) {
    std::error_code ec;
    return fs::is_directory(fs::symlink_status(p,ec));
}
inline bool text_file(const fs::path& p, std::string& data, size_t limit=max_input) {
    std::error_code ec;
    if (!fs::is_regular_file(fs::symlink_status(p,ec))) return false;
    const auto size=fs::file_size(p,ec);
    if (ec || size>limit) return false;
    std::ifstream in(p,std::ios::binary);
    if (!in) return false;
    data.resize(size+1);
    in.read(data.data(),static_cast<std::streamsize>(data.size()));
    const auto count=static_cast<size_t>(in.gcount());
    if (count>size || in.bad()) return false;
    data.resize(count);
    return data.find('\0')==data.npos;
}
inline std::string_view trim(std::string_view s) {
    constexpr std::string_view ws=" \t\r\n";
    const auto begin=s.find_first_not_of(ws);
    if(begin==s.npos) return {};
    return s.substr(begin,s.find_last_not_of(ws)-begin+1);
}
using Color=std::array<double,3>;
inline std::optional<Color> color(const nlohmann::json& roles,std::string_view key) {
    const auto it=roles.find(key);
    const auto* hex=it!=roles.end()?it->get_ptr<const std::string*>():nullptr;
    if(!hex || hex->size()!=7 || hex->front()!='#' ||
       hex->find_first_not_of("0123456789abcdefABCDEF",1)!=hex->npos)return std::nullopt;
    Color result{};
    for(size_t i=0;i<3;++i)result[i]=std::stoi(hex->substr(1+2*i,2),nullptr,16)/255.;
    return result;
}
inline std::optional<double> percent(std::string_view input,double limit=100.) {
    try {
        const auto text=std::string(trim(input));
        size_t used=0;const auto n=std::stod(text,&used);
        if(used==text.size()&&std::isfinite(n)&&n>=0&&n<=limit)return n;
    } catch(const std::exception&) {}
    return std::nullopt;
}
inline bool hsl(Color& x,std::string_view op,double pct) {
    const auto [r,g,b]=x;
    const auto lo=std::min({r,g,b}),hi=std::max({r,g,b}),d=hi-lo;
    double l=(lo+hi)/2.,h=0.,sat=d>0.?d/(1.-std::abs(2.*l-1.)):0.;
    if(d>0.){
        if(hi==r)h=std::fmod((g-b)/d+6.,6.);
        else if(hi==g)h=(b-r)/d+2.;
        else h=(r-g)/d+4.;
    }
    const auto amt=pct*.01;
    if(op=="lighten")l=std::clamp(l+amt,0.,1.);
    else if(op=="darken")l=std::clamp(l-amt,0.,1.);
    else if(op=="set_saturation")sat=std::clamp(amt,0.,1.);
    else if(op=="saturate")sat=std::clamp(sat+amt,0.,1.);
    else if(op=="desaturate")sat=std::clamp(sat-amt,0.,1.);
    else if(op=="set_hue")h=std::fmod(pct,360.)/60.;
    else return false;
    const auto c=(1.-std::abs(2.*l-1.))*sat,m=l-c/2.;
    const auto q=c*(1.-std::abs(std::fmod(h,2.)-1.));
    x=h<1?Color{c,q,0}:h<2?Color{q,c,0}:h<3?Color{0,c,q}:
      h<4?Color{0,q,c}:h<5?Color{q,0,c}:Color{c,0,q};
    for(auto& channel:x)channel+=m;
    return true;
}
inline std::optional<std::string> expand(std::string_view expression,const nlohmann::json& active,
    const nlohmann::json& palettes,std::string_view wallpaper) {
    auto pipe=expression.find('|');
    auto key=trim(expression.substr(0,pipe));
    if(key=="wallpaper.json"&&pipe==expression.npos)
        return nlohmann::json(std::string(wallpaper)).dump(-1,' ',false,nlohmann::json::error_handler_t::replace);
    bool stripped=key.ends_with(".hex_stripped");
    if(stripped) key.remove_suffix(13);
    else if(key.ends_with(".hex")) key.remove_suffix(4);
    const auto* roles=&active;
    if(key.starts_with("light.")||key.starts_with("dark.")) {
        const auto dot=key.find('.');
        const auto mode=palettes.find(key.substr(0,dot));
        if(mode==palettes.end())return std::nullopt;
        roles=&*mode;key.remove_prefix(dot+1);
    }
    auto value=color(*roles,key);
    if(!value)return std::nullopt;
    unsigned filters=0;
    while(pipe!=expression.npos&&filters++<16) {
        expression.remove_prefix(pipe+1);pipe=expression.find('|');
        const auto f=trim(expression.substr(0,pipe));const auto colon=f.find(':');
        if(colon==f.npos)return std::nullopt;
        const auto op=trim(f.substr(0,colon)),args=trim(f.substr(colon+1));
        if(op=="mix") {
            const auto sep=args.find(':');
            if(sep==args.npos)return std::nullopt;
            const auto other=color(*roles,trim(args.substr(0,sep)));
            const auto amount=percent(args.substr(sep+1));
            if(!other||!amount)return std::nullopt;
            for(size_t i=0;i<3;++i)(*value)[i]=std::lerp((*value)[i],(*other)[i],*amount/100.);
        } else {
            const auto amount=percent(args,op=="set_hue"?360.:100.);
            if(!amount||!hsl(*value,op,*amount))return std::nullopt;
        }
    }
    if(pipe!=expression.npos)return std::nullopt;
    constexpr std::string_view digits="0123456789abcdef";
    std::string out=stripped?"":"#";
    for(double c:*value) {
        const auto v=static_cast<unsigned>(std::lround(255.*std::clamp(c,0.,1.)));
        out+=digits[v>>4];out+=digits[v&15u];
    }
    return out;
}
inline std::string substitute(std::string_view data,const nlohmann::json& roles,
    const nlohmann::json& palettes={},std::string_view wallpaper={}) {
    std::string out;
    while(!data.empty()){
        const auto start=data.find("{{");
        if(start==data.npos){out+=data;break;}
        const auto end=data.find("}}",start+2);
        if(end==data.npos){out+=data;break;}
        out+=data.substr(0,start);
        auto replaced=expand(data.substr(start+2,end-start-2),roles,palettes,wallpaper);
        if(replaced)out+=*replaced;
        else out+=data.substr(start,end+2-start);
        data.remove_prefix(end+2);
    }
    return out;
}
inline bool write_file(const fs::path& path,const std::string& data) {
    auto tmp=(path.parent_path()/".jes-template-XXXXXX").string();
    const int fd=::mkstemp(tmp.data());
    if(fd<0) return false;
    size_t off=0;
    while (off<data.size()) {
        const auto n=::write(fd,data.data()+off,data.size()-off);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) break;
        off+=static_cast<size_t>(n);
    }
    if(::close(fd)==0 && off==data.size() && ::rename(tmp.c_str(),path.c_str())==0) return true;
    ::unlink(tmp.c_str());
    return false;
}
inline bool within(const fs::path& path,const fs::path& root) {
    auto part=path.begin();
    for(auto prefix=root.begin();prefix!=root.end();++prefix,++part)
        if(part==path.end()||*part!=*prefix)return false;
    return true;
}

inline std::optional<fs::path> output_path(std::string value,const fs::path& home,const fs::path& config) {
    if(value.empty()||value.size()>4096||value.find_first_of("\r\n")!=value.npos)return std::nullopt;
    if(value.starts_with("~/"))value.replace(0,1,home.string());
    fs::path dest(value);
    if(dest.filename().empty()||dest.filename()=="."||dest.filename()=="..")return std::nullopt;
    if(!dest.is_absolute())dest=home/dest;
    std::error_code ec;
    // Do not write to arbitrary filesystem paths or overwrite JES inputs.
    auto parent=fs::canonical(dest.parent_path(),ec);
    if(ec||!within(parent,home)||within(parent,config)||!real_dir(parent))return std::nullopt;
    dest=parent/dest.filename();
    const auto type=fs::symlink_status(dest,ec).type();
    if(type!=fs::file_type::not_found&&type!=fs::file_type::regular)return std::nullopt;
    return dest;
}

using Snapshot=std::map<std::string,std::pair<std::string,bool>,std::less<>>;

inline bool private_dir(const fs::path& path) {
    struct stat s{};
    return ::lstat(path.c_str(),&s)==0 && S_ISDIR(s.st_mode) && s.st_uid==::geteuid() &&
        !(s.st_mode&(S_IRWXG|S_IRWXO));
}
inline bool make_private_dir(const fs::path& path) {
    if(::mkdir(path.c_str(),0700)!=0 && errno!=EEXIST)return false;
    return private_dir(path);
}
inline std::optional<Snapshot> snapshot(const fs::path& path) {
    if(!real_dir(path))return std::nullopt;
    Snapshot result;
    size_t bytes=0;
    std::error_code ec;
    for(fs::directory_iterator it(path,ec),end; !ec&&it!=end;it.increment(ec)) {
        const auto name=it->path().filename().string();
        if(!safe_name(name)||result.size()>=32)return std::nullopt;
        const int fd=::open(it->path().c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
        if(fd<0) return std::nullopt;
        struct stat st{};
        if(::fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<0||
           static_cast<size_t>(st.st_size)>max_input||(bytes+=static_cast<size_t>(st.st_size))>1024*1024) {
            ::close(fd);return std::nullopt;
        }
        std::string value(static_cast<size_t>(st.st_size)+1,'\0');
        size_t off=0;
        while(off<value.size()) {
            const auto n=::read(fd,value.data()+off,value.size()-off);
            if(n<0 && errno==EINTR)continue;
            if(n<0){::close(fd);return std::nullopt;}
            if(n==0)break;
            off+=static_cast<size_t>(n);
        }
        ::close(fd);
        if(off!=static_cast<size_t>(st.st_size))return std::nullopt;
        value.resize(off);
        result.emplace(name,std::pair{std::move(value),bool(st.st_mode&S_IXUSR)});
    }
    if(ec||!result.contains("props.toml")||!result.contains("light")||!result.contains("dark"))return std::nullopt;
    return result;
}
inline fs::path approved_copy(const fs::path& state,std::string_view name,const fs::path& source) {
    const auto root=state/"JES-template-trust";
    const auto slot=root/name;
    if(!private_dir(root)||!private_dir(slot))return {};
    std::string token;
    if(!text_file(slot/"approved",token,80)||!safe_name(token)||!token.starts_with("snapshot-"))return {};
    const auto approval=slot/token;
    if(!private_dir(approval))return {};
    const auto live=snapshot(source), accepted=snapshot(approval);
    return live&&accepted&&*live==*accepted?approval:fs::path{};
}
inline bool save_approval(const fs::path& state,std::string_view name,const Snapshot& data) {
    const auto root=state/"JES-template-trust",slot=root/name;
    std::error_code ec;
    fs::create_directories(state,ec);
    if(ec||!make_private_dir(root)||!make_private_dir(slot))return false;
    auto temporary=(slot/"snapshot-XXXXXX").string();
    if(!::mkdtemp(temporary.data()))return false;
    const fs::path target(temporary);
    for(const auto& [file,item]:data)
        if(!write_file(target/file,item.first) || (item.second&&::chmod((target/file).c_str(),0700)!=0)){
            fs::remove_all(target,ec);return false;
        }
    if(!write_file(slot/"approved",target.filename().string())) {
        fs::remove_all(target,ec);return false;
    }
    return true;
}
inline int trust_all(const fs::path& base) {
    if(!::isatty(STDIN_FILENO)) {
        std::cerr<<"Bulk approval requires an interactive terminal. Nothing was approved.\n";
        return 2;
    }
    const auto source=base/".config/JES/templates",state=base/".local/state";
    std::map<std::string,std::pair<Snapshot,std::string>,std::less<>> pending;
    std::error_code ec;
    if(!real_dir(source)) {
        std::cout<<"No templates found.\n";return 0;
    }
    size_t seen=0,total_bytes=0;
    for(fs::directory_iterator it(source,ec),end; !ec&&it!=end;it.increment(ec)) {
        if(++seen>max_entries){std::cerr<<"Too many templates for one approval. Nothing was approved.\n";return 1;}
        const auto dir=it->path();
        if(!real_dir(dir)||!fs::exists(dir/"props.toml",ec))continue;
        const auto name=dir.filename().string();
        if(!safe_name(name)){std::cerr<<"Invalid template folder. Nothing was approved.\n";return 1;}
        auto data=snapshot(dir);
        if(!data){std::cerr<<name<<": incomplete or invalid template. Nothing was approved.\n";return 1;}
        for(const auto& [file,item]:*data)total_bytes+=item.first.size();
        if(total_bytes>32*1024*1024){std::cerr<<"Templates exceed the batch size limit. Nothing was approved.\n";return 1;}
        std::string effects;
        try {
            const auto props=toml::parse(data->at("props.toml").first);
            if(!props["enabled"].value_or(true))effects+=" [disabled]";
            const auto* outputs=props["outputs"].as_array();
            if(outputs&&!outputs->empty()) effects+=" [writes output]";
            const auto* hook=props["after-load"].as_array();
            if(!hook)hook=props["after_load"].as_array();
            if(hook&&!hook->empty())effects+=" [runs hook on refresh]";
        } catch(const toml::parse_error&) {
            std::cerr<<name<<": invalid props.toml. Nothing was approved.\n";return 1;
        }
        const auto previous=approved_copy(state,name,dir);
        if(!previous.empty()&&snapshot(previous)==data)continue;
        pending.emplace(name,std::pair{std::move(*data),std::move(effects)});
    }
    if(ec){std::cerr<<"Could not scan templates. Nothing was approved.\n";return 1;}
    if(pending.empty()) {
        std::cout<<"No new template revisions need approval.\n";return 0;
    }
    std::cout<<"Approve "<<pending.size()<<" local template revision(s):\n";
    for(const auto& [name,entry]:pending)std::cout<<"  "<<name<<entry.second<<'\n';
    std::cout<<"Unlisted, new and edited revisions will not be approved. No hook runs now.\n"
               "Are you sure? [y/N] "<<std::flush;
    std::string answer;
    if(!std::getline(std::cin,answer) ||
        (trim(answer)!="y"&&trim(answer)!="Y"&&trim(answer)!="yes"&&trim(answer)!="Yes"&&trim(answer)!="YES")){
        std::cout<<"Cancelled. Nothing was approved.\n";return 0;
    }
    for(const auto& [name,entry]:pending){
        const auto current=snapshot(source/name);
        if(!current||*current!=entry.first){
            std::cerr<<name<<": changed after the prompt. Nothing was approved.\n";return 1;
        }
    }
    size_t applied=0;
    for(const auto& [name,entry]:pending){
        if(!save_approval(state,name,entry.first)){
            std::cerr<<name<<": could not save approval. Approved "<<applied<<" of "<<pending.size()<<".\n";
            return 1;
        }
        ++applied;
    }
    std::cout<<"Approved "<<applied<<" exact template revision(s). No hook was run.\n";
    return 0;
}
inline int trust_cli(bool revoke,std::string_view name) {
    const auto* home=std::getenv("HOME");
    if(home&&*home&&!revoke&&name=="--all")return trust_all(home);
    if(!home||!*home||!safe_name(name)) {
        std::cerr<<"Use a template folder name made of letters, digits, dot, underscore or hyphen.\n";
        return 2;
    }
    const fs::path base(home);
    const auto state=base/".local/state", root=state/"JES-template-trust", slot=root/name;
    if(revoke) {
        if(!private_dir(root)||!private_dir(slot))return 0;
        std::error_code ec;fs::remove(slot/"approved",ec);
        if(ec)return 1;
        std::cout<<"Template trust revoked.\n";
        return 0;
    }
    const auto data=snapshot(base/".config/JES/templates"/name);
    if(!data) {
        std::cerr<<"Template must contain props.toml, light and dark plus at most 29 regular top-level files.\n";
        return 1;
    }
    try {
        (void)toml::parse(data->at("props.toml").first);
    } catch(const toml::parse_error&) {
        std::cerr<<"Invalid template props.toml.\n";return 1;
    }
    if(!save_approval(state,name,*data))return 1;
    std::cout<<"Approved this exact template revision. Refresh templates to apply it.\n";
    return 0;
}

inline bool spawn_reload(std::vector<std::string> arguments,const fs::path& config,
    const fs::path& output,bool light) {
    if(arguments.empty()||arguments.front().empty())return false;
    const auto* home=std::getenv("HOME");
    std::vector<char*> argv;
    for(auto& arg:arguments){
        if(home&&arg.starts_with("~/"))arg.replace(0,1,home);
        argv.push_back(arg.data());
    }
    argv.push_back(nullptr);
    std::vector<std::string> executables;
    if(arguments.front().find('/')!=std::string::npos) executables.push_back(arguments.front());
    else if(const auto* raw_path=std::getenv("PATH")) {
        std::string_view path=raw_path;
        while(!path.empty()&&executables.size()<128) {
            const auto colon=path.find(':');
            const auto directory=path.substr(0,colon);
            if(directory.starts_with('/'))
                executables.push_back((fs::path(directory)/arguments.front()).string());
            if(colon==path.npos)break;
            path.remove_prefix(colon+1);
        }
    }
    if(executables.empty())return false;
    std::vector<std::string> env_strings;
    // In particular, do not forward API-key or token variables.
    for(const char* key:{"HOME","USER","PATH","LANG","LC_ALL","DISPLAY","WAYLAND_DISPLAY",
                         "XDG_RUNTIME_DIR","XDG_CONFIG_HOME","XDG_DATA_HOME","XDG_STATE_HOME",
                         "XDG_CACHE_HOME","DBUS_SESSION_BUS_ADDRESS","SWAYSOCK","TERM"})
        if(const auto* value=std::getenv(key))env_strings.push_back(std::string(key)+"="+value);
    env_strings.push_back("JES_THEME_FILE="+output.string());
    env_strings.push_back(light?"JES_THEME_MODE=light":"JES_THEME_MODE=dark");
    std::vector<char*> env;
    for(auto& line:env_strings)env.push_back(line.data());
    env.push_back(nullptr);
    sigset_t empty;sigemptyset(&empty);
    // Detached and reaped: no long-lived thread or command interpreter.
    const auto pid=::fork();
    if(pid<0)return false;
    if(pid==0){
        if(::setsid()<0)_exit(126);
        const auto worker=::fork();
        if(worker<0)_exit(126);
        if(worker>0)_exit(0);
        ::sigprocmask(SIG_SETMASK,&empty,nullptr);
        if(::chdir(config.c_str())!=0)_exit(126);
        const int fd=::open("/dev/null",O_RDWR);
        if(fd<0)_exit(126);
        for(int target:{STDIN_FILENO,STDOUT_FILENO,STDERR_FILENO})
            if(::dup2(fd,target)<0)_exit(126);
        if(fd>STDERR_FILENO)::close(fd);
        for(const auto& executable:executables) {
            ::execve(executable.c_str(),argv.data(),env.data());
            if(errno!=ENOENT&&errno!=ENOTDIR&&errno!=EACCES)break;
        }
        _exit(127);
    }
    int status=0;
    pid_t waited;
    do {waited=::waitpid(pid,&status,0);} while(waited<0&&errno==EINTR);
    return waited==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0;
}

inline std::optional<std::vector<std::string>> strings(const toml::node_view<const toml::node>& field,size_t max) {
    std::vector<std::string> out;
    if(!field)return out;
    const auto* array=field.as_array();
    if(!array||array->size()>max)return std::nullopt;
    for(const auto& item:*array) {
        auto s=item.value_exact<std::string>();
        if(!s||s->size()>4096||s->find('\0')!=s->npos||s->find_first_of("\r\n")!=s->npos)return std::nullopt;
        out.push_back(std::move(*s));
    }
    return out;
}

// Unapproved templates may only produce the JES state preview.
// Explicit trust is tied to a private copy of the exact template revision.
inline Result render(const fs::path& source,const fs::path& output,bool light,const nlohmann::json& roles,
    const nlohmann::json& palettes={},std::string_view wallpaper={}) {
    Result out;
    if(!real_dir(source)) return out;
    std::error_code ec;
    const auto config=fs::canonical(source.parent_path(),ec);
    if(ec){++out.failed;return out;}
    const auto* h=std::getenv("HOME");
    const auto home=h?fs::canonical(h,ec):fs::path{};
    size_t launched=0;
    size_t seen=0;
    for(fs::directory_iterator it(source,ec),end; !ec && it!=end && seen<max_entries; it.increment(ec),++seen) {
        const auto dir=it->path();
        const auto name=dir.filename().string();
        if(!safe_name(name) || !real_dir(dir)) continue;
        std::string props, data, old;
        if(!text_file(dir/"props.toml",props,8192)) { ++out.failed; continue; }
        try {
            auto cfg=toml::parse(props);
            const auto asks_for_effects=bool(cfg["outputs"])||bool(cfg["after-load"])||bool(cfg["after_load"]);
            const auto approval=asks_for_effects?approved_copy(output.parent_path(),name,dir):fs::path{};
            const auto effectful=!approval.empty();
            const auto selected=effectful?approval:dir;
            if(effectful) {
                if(!text_file(selected/"props.toml",props,8192)){++out.failed;continue;}
                cfg=toml::parse(props);
            }
            if(!cfg["enabled"].value_or(true)) continue;
            const auto file=cfg["file"].value_or(std::string{"theme"});
            if(!safe_name(file) || !text_file(selected/(light?"light":"dark"),data)) { ++out.failed; continue; }
            const auto outputs=effectful?strings(std::as_const(cfg)["outputs"],16):std::optional{std::vector<std::string>{}};
            const auto hook_key=cfg.contains("after-load")?"after-load":"after_load";
            const auto hook=effectful?strings(std::as_const(cfg)[hook_key],16):std::optional{std::vector<std::string>{}};
            if(!outputs||!hook||(!hook->empty()&&hook->front().empty())){++out.failed;continue;}
            std::set<fs::path> destinations;fs::path first_output;
            if(outputs->empty()) {
                const auto target=output/name;
                std::error_code err;
                fs::create_directories(output,err);
                if(err || !real_dir(output)) { ++out.failed; continue; }
                fs::create_directory(target,err);
                if(err || !real_dir(target)) { ++out.failed; continue; }
                first_output=target/file;destinations.insert(first_output);
            } else {
                bool valid=!home.empty();
                for(const auto& value:*outputs) {
                    const auto path=output_path(value,home,config);
                    if(!path){valid=false;break;}
                    if(first_output.empty())first_output=*path;
                    destinations.insert(*path);
                }
                if(!valid){++out.failed;continue;}
            }
            const auto rendered=substitute(data,roles,palettes,wallpaper);
            bool changed=false,complete=true;
            for(const auto& path:destinations) {
                if(text_file(path,old,rendered.size())&&old==rendered) continue;
                if(write_file(path,rendered))changed=true;
                else complete=false;
            }
            if(changed)++out.updated;
            if(!complete)++out.failed;
            if(changed && complete && !hook->empty()) {
                if(launched<16 && spawn_reload(*hook,approval,first_output,light))++launched;
                else ++out.failed;
            }
        } catch(const toml::parse_error&) { ++out.failed; }
    }
    if(ec) ++out.failed;
    return out;
}
}
