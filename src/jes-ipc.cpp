#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <poll.h>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
int main(int argc,char** argv){
    if(argc<2||argc>3){std::cerr<<"usage: jes-ipc COMMAND [ARG]\n";return 2;}
    const char* r=std::getenv("XDG_RUNTIME_DIR"); if(!r||!*r)return 2;
    std::string path=std::string(r)+"/jes.sock", msg=argv[1]; if(argc==3)msg+='\n',msg+=argv[2];
    sockaddr_un a{};a.sun_family=AF_UNIX;if(path.size()>=sizeof(a.sun_path))return 2;
    std::memcpy(a.sun_path,path.c_str(),path.size()+1);
    int fd=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);if(fd<0)return 1;
    sockaddr_un local{};local.sun_family=AF_UNIX;
    if(bind(fd,reinterpret_cast<sockaddr*>(&local),sizeof(sa_family_t))<0 || connect(fd,reinterpret_cast<sockaddr*>(&a),sizeof(a))<0 || send(fd,msg.data(),msg.size(),0)!=static_cast<ssize_t>(msg.size())){perror("jes-ipc");close(fd);return 1;}
    pollfd p{fd,POLLIN,0};if(poll(&p,1,2000)<=0){std::cerr<<"JES IPC timeout\n";close(fd);return 1;}
    char buf[8192];auto n=recv(fd,buf,sizeof(buf),0);close(fd);if(n<0)return 1;
    std::string reply(buf,n);if(reply=="OK")return 0;std::cerr<<reply<<'\n';return 1;
}
