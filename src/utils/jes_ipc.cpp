#include "jes_ipc.hpp"
#include <cstddef>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <stdexcept>
#include <utility>
namespace JES {
IPC::~IPC() { stop(); }
void IPC::bind(std::string n, Handler h) { handlers_.insert_or_assign(std::move(n), std::move(h)); }
void IPC::bind(std::string n, std::function<void()> h) { bind(std::move(n), [h=std::move(h)](const std::string&){h();}); }
void IPC::start() {
    if (fd_ >= 0) return;
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    if (!runtime || !*runtime) throw std::runtime_error("XDG_RUNTIME_DIR missing");
    std::string path = std::string(runtime)+"/jes.sock";
    sockaddr_un addr{}; addr.sun_family=AF_UNIX;
    if (path.size() >= sizeof(addr.sun_path)) throw std::runtime_error("IPC path too long");
    std::memcpy(addr.sun_path,path.c_str(),path.size()+1);
    lock_=open((path+".lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    if (lock_<0 || flock(lock_,LOCK_EX|LOCK_NB)<0) { stop(); throw std::runtime_error("JES IPC already running or lock failed"); }
    fd_=socket(AF_UNIX,SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    if(fd_<0){stop();throw std::runtime_error("IPC socket failed");}
    unlink(path.c_str());
    if(::bind(fd_,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))<0){stop();throw std::runtime_error("IPC bind failed");}
    path_=path;
    if(chmod(path_.c_str(),0600)<0){stop();throw std::runtime_error("IPC chmod failed");}
}
void IPC::stop() noexcept {
    if(fd_>=0){close(fd_);fd_=-1;}
    if(!path_.empty()){unlink(path_.c_str());path_.clear();}
    if(lock_>=0){close(lock_);lock_=-1;}
}
bool IPC::dispatch(){
    for(int i=0;i<32;++i){
        char buf[8192]; sockaddr_un peer{}; socklen_t len=sizeof(peer);
        auto n=recvfrom(fd_,buf,sizeof(buf),MSG_TRUNC,reinterpret_cast<sockaddr*>(&peer),&len);
        if(n<0){if(errno==EINTR)continue;break;}
        std::string reply="OK";
        try {
            if(n>=static_cast<ssize_t>(sizeof(buf))) throw std::runtime_error("request too large");
            std::string request(buf,n); auto split=request.find('\n');
            auto it=handlers_.find(request.substr(0,split));
            if(it==handlers_.end()) throw std::runtime_error("unknown command");
            it->second(split==std::string::npos?std::string{}:request.substr(split+1));
        } catch(const std::exception& e){reply=std::string("ERR ")+e.what();} catch(...){reply="ERR handler failed";}
        if(len>offsetof(sockaddr_un,sun_path)) (void)sendto(fd_,reply.data(),reply.size(),MSG_DONTWAIT,reinterpret_cast<sockaddr*>(&peer),len);
    }
    return true;
}
}
