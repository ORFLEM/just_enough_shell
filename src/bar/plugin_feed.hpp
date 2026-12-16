#pragma once

#include <nlohmann/json.hpp>
#include <array>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <fcntl.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>

namespace JES::plugin_bar {
using Json = nlohmann::json;

inline bool valid_uuid(std::string_view id) {
    if (id.size()!=36) return false;
    for (std::size_t i=0;i<id.size();++i) {
        if (i==8||i==13||i==18||i==23) {
            if (id[i]!='-') return false;
        } else if (std::string_view("0123456789abcdefABCDEF").find(id[i])==std::string_view::npos) return false;
    }
    return true;
}

inline std::filesystem::path directory() {
    namespace fs=std::filesystem;
    if (const auto* state=std::getenv("XDG_STATE_HOME"); state && fs::path(state).is_absolute())
        return fs::path(state)/"JES/plugin-bar";
    if (const auto* home=std::getenv("HOME"); home && fs::path(home).is_absolute())
        return fs::path(home)/".local/state/JES/plugin-bar";
    return {};
}

inline Json read_payload(std::string_view uuid) {
    if (!valid_uuid(uuid)) return Json::object();
    const auto root=directory();
    if (root.empty()) return Json::object();
    struct Fd {
        int n;
        ~Fd() { if (n>=0) ::close(n); }
    };
    const Fd dir{::open(root.c_str(), O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC)};
    if (dir.n<0) return Json::object();
    const auto filename=std::string(uuid)+".json";
    const Fd fd{::openat(dir.n,filename.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK)};
    struct stat st{};
    constexpr std::size_t ceiling=16*1024;
    if (fd.n<0||::fstat(fd.n,&st)<0||!S_ISREG(st.st_mode)||st.st_uid!=::geteuid()||
        (st.st_mode&(S_IWGRP|S_IWOTH))||st.st_size<=0||st.st_size>static_cast<off_t>(ceiling)) return Json::object();
    std::array<char,ceiling+1> bytes;
    std::size_t count=0;
    while (count<bytes.size()) {
        const auto n=::read(fd.n,bytes.data()+count,bytes.size()-count);
        if (n<0&&errno==EINTR) continue;
        if (n<0) return Json::object();
        if (n==0) break;
        count+=static_cast<std::size_t>(n);
    }
    if (count>ceiling) return Json::object();
    // Bound nesting before entering the DOM parser. The file is untrusted and a byte cap alone
    // still permits thousands of nested empty objects.
    unsigned depth=0;
    bool quoted=false, escaped=false;
    for (std::size_t i=0;i<count;++i) {
        const auto ch=bytes[i];
        if (quoted) {
            if (escaped) escaped=false;
            else if (ch=='\\') escaped=true;
            else if (ch=='"') quoted=false;
        } else if (ch=='"') quoted=true;
        else if (ch=='{'||ch=='[') {if (++depth>12) return Json::object();}
        else if (ch=='}'||ch==']') {if (depth==0) return Json::object(); --depth;}
    }
    auto data=Json::parse(bytes.data(),bytes.data()+count,nullptr,false);
    return data.is_object()?std::move(data):Json::object();
}

inline Json read(std::string_view uuid) {
    auto data=read_payload(uuid);
    const auto widgets=data.find("widgets");
    if (widgets==data.end()||!widgets->is_object()||widgets->size()>8) return Json::object();
    return data;
}

class Monitor {
    int fd_=-1, parent_=-1, leaf_=-1;
    std::filesystem::path root_;
    void watch_leaf() {
        if (leaf_>=0) ::inotify_rm_watch(fd_,leaf_);
        leaf_=::inotify_add_watch(fd_,root_.c_str(),IN_ONLYDIR|IN_DONT_FOLLOW|
              IN_CLOSE_WRITE|IN_MOVED_TO|IN_MOVED_FROM|IN_DELETE|IN_DELETE_SELF|IN_MOVE_SELF);
    }
public:
    Monitor()=default;
    Monitor(const Monitor&)=delete;
    Monitor& operator=(const Monitor&)=delete;
    ~Monitor(){ if(fd_>=0)::close(fd_); }
    int start() {
        if (fd_>=0) return fd_;
        root_=directory();
        if (root_.empty()) return -1;
        std::error_code ec;
        std::filesystem::create_directories(root_.parent_path(),ec);
        if (ec) return -1;
        if (::mkdir(root_.c_str(),0700)<0&&errno!=EEXIST) return -1;
        fd_=::inotify_init1(IN_NONBLOCK|IN_CLOEXEC);
        if (fd_<0) return -1;
        parent_=::inotify_add_watch(fd_,root_.parent_path().c_str(),IN_ONLYDIR|IN_DONT_FOLLOW|
                   IN_CREATE|IN_MOVED_TO|IN_MOVED_FROM|IN_DELETE);
        watch_leaf();
        if (parent_<0&&leaf_<0) { ::close(fd_);fd_=-1; }
        return fd_;
    }
    bool drain() {
        if (fd_<0) return false;
        alignas(inotify_event) std::array<char,8192> events{};
        bool changed=false,rearm=false;
        for (;;) {
            auto n=::read(fd_,events.data(),events.size());
            if (n<0&&errno==EINTR) continue;
            if (n<=0) break;
            for (std::size_t cursor=0;cursor+sizeof(inotify_event)<=static_cast<std::size_t>(n);) {
                const auto* event=reinterpret_cast<const inotify_event*>(events.data()+cursor);
                cursor+=sizeof(inotify_event)+event->len;
                if (event->mask&IN_Q_OVERFLOW) { changed=rearm=true; continue; }
                const std::string_view name=event->len?std::string_view(event->name):std::string_view{};
                if (event->wd==parent_&&name=="plugin-bar") changed=rearm=true;
                if (event->wd==leaf_) {
                    if (event->mask&(IN_DELETE_SELF|IN_MOVE_SELF|IN_IGNORED)) changed=rearm=true;
                    else if (name.ends_with(".json")&&valid_uuid(name.substr(0,name.size()-5))) changed=true;
                }
            }
        }
        if (rearm) watch_leaf();
        return changed;
    }
};
} // namespace JES::plugin_bar
