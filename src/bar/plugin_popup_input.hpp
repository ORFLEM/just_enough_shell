#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace JES::plugin_popup_input {
inline constexpr std::string_view directory="jes-plugin-popup-input";

inline constexpr bool token(std::string_view id) {
    constexpr std::string_view allowed="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-";
    return !id.empty() && id.size()<=40 && id.front()!='.' && id.find_first_not_of(allowed)==id.npos;
}
inline constexpr bool uuid_valid(std::string_view id) {
    if(id.size()!=36)return false;
    for(std::size_t n=0;n<id.size();++n) {
        if(n==8||n==13||n==18||n==23){if(id[n]!='-')return false;}
        else if(std::string_view("0123456789abcdefABCDEF").find(id[n])==id.npos)return false;
    }
    return true;
}
inline constexpr bool allowed(std::string_view action) {
    return action=="click"||action=="right_click"||action=="middle_click"||action=="scroll";
}

struct Fd {
    int value=-1;
    explicit Fd(int fd):value(fd){}
    ~Fd(){ if(value>=0)::close(value); }
    Fd(const Fd&)=delete;
    Fd& operator=(const Fd&)=delete;
};

inline bool private_dir(int fd,uid_t owner) {
    struct stat st{};
    return fd>=0 && ::fstat(fd,&st)==0 && S_ISDIR(st.st_mode) &&
        st.st_uid==owner && (st.st_mode&0077)==0;
}

// A best-effort typed event for an already-authorized visible widget. It
// never starts a process, probes a network address, or waits for a reply.
inline bool send(std::string_view uuid,std::string_view widget,std::string_view item,
                 std::string_view action,int delta=0) {
    if(!uuid_valid(uuid)||!token(widget)||!token(item)||!allowed(action))return false;
    if(action=="scroll") {
        if(delta==0)return false;
        delta=std::clamp(delta,-120,120);
    } else delta=0;
    const auto* runtime=std::getenv("XDG_RUNTIME_DIR");
    if(!runtime||runtime[0]!='/')return false;
    const auto owner=::geteuid();
    const Fd root(::open(runtime,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW));
    if(!private_dir(root.value,owner))return false;
    const Fd endpoints(::openat(root.value,directory.data(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW));
    if(!private_dir(endpoints.value,owner))return false;
    const auto endpoint=std::string(uuid)+".sock";
    struct stat st{};
    if(::fstatat(endpoints.value,endpoint.c_str(),&st,AT_SYMLINK_NOFOLLOW)!=0 ||
       !S_ISSOCK(st.st_mode)||st.st_uid!=owner||(st.st_mode&0077)!=0)return false;
    // Use the opened directory to prevent path substitution through its parents.
    const auto path="/proc/self/fd/"+std::to_string(endpoints.value)+"/"+endpoint;
    sockaddr_un address{.sun_family=AF_UNIX,.sun_path={}};
    if(path.size()>=sizeof(address.sun_path))return false;
    std::memcpy(address.sun_path,path.c_str(),path.size()+1);
    const auto len=static_cast<socklen_t>(offsetof(sockaddr_un,sun_path)+path.size()+1);
    const Fd socket(::socket(AF_UNIX,SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0));
    if(socket.value<0)return false;
    const auto message=nlohmann::json{{"api",1},{"widget",widget},{"item",item},
                                      {"action",action},{"delta",delta}}.dump();
    return ::sendto(socket.value,message.data(),message.size(),MSG_DONTWAIT|MSG_NOSIGNAL,
                    reinterpret_cast<const sockaddr*>(&address),len)==static_cast<ssize_t>(message.size());
}
}
