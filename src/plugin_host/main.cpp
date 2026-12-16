#include "jes-native-panel.h"
#include <dlfcn.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <signal.h>
#include <unistd.h>
#include <array>
#include <filesystem>
#include <sys/wait.h>
#include <fcntl.h>
#include <cerrno>
#include <string_view>
#include <iostream>
#include <string>
static std::filesystem::path build(const char* root,const char* file) {
    std::error_code ec;
    auto self=std::filesystem::read_symlink("/proc/self/exe",ec);
    if(ec)return {};
    const auto compiler=self.parent_path()/"jes-native-build";
    int fds[2];
    if(pipe2(fds,O_CLOEXEC)<0)return {};
    auto pid=fork();
    if(pid==0) {
        if(dup2(fds[1],STDOUT_FILENO)<0)_exit(126);
        const auto parent=getppid();
        if(prctl(PR_SET_PDEATHSIG,SIGKILL)||parent==1||getppid()!=parent)_exit(126);
        execl(compiler.c_str(),compiler.c_str(),root,file,static_cast<char*>(nullptr));
        _exit(127);
    }
    close(fds[1]);
    if(pid<0){close(fds[0]);return {};}
    std::string result;
    for(;;) {
        char buf[4096];
        auto n=read(fds[0],buf,sizeof(buf));
        if(n<0&&errno==EINTR)continue;
        if(n<=0)break;
        result.append(buf,size_t(n));
        if(result.size()>4096){kill(pid,SIGKILL);break;}
    }
    close(fds[0]);
    int status{};
    pid_t waited;
    do {waited=waitpid(pid,&status,0);}while(waited<0&&errno==EINTR);
    if(result.ends_with('\n'))result.pop_back();
    auto path=std::filesystem::path(result);
    if(waited!=pid||!WIFEXITED(status)||WEXITSTATUS(status)||result.empty()||result.size()>4096||
       result.find_first_of("\r\n")!=std::string::npos||result.find('\0')!=std::string::npos||
       !path.is_absolute()||path.extension()!=".so"||!std::filesystem::is_regular_file(path,ec))return {};
    return path;
}
int main(int argc,char** argv){
    if(argc!=4||std::string_view(argv[1])!="--source")return 2;
    const auto parent=getppid();
    if(prctl(PR_SET_PDEATHSIG,SIGKILL)||parent==1||getppid()!=parent)return 2;
    if(prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0))return 2;
    const rlimit no_core{0,0};
    if(setrlimit(RLIMIT_CORE,&no_core))return 2;
    alarm(38);
    std::array<char,65537> input{},output{};
    std::cin.read(input.data(),input.size());
    const auto n=std::cin.gcount();
    if(n<=0||n>=int(input.size()))return 2;
    const auto library=build(argv[2],argv[3]);
    if(library.empty()||!library.is_absolute())return 3;
    void* h=dlopen(library.c_str(),RTLD_NOW|RTLD_LOCAL);
    if(!h)return 3;
    auto fn=reinterpret_cast<decltype(&jes_isolated_panel_v1)>(dlsym(h,"jes_isolated_panel_v1"));
    if(!fn)return 3;
    auto written=fn(input.data(),output.data(),output.size()-1);
    if(written<=0||written>=ptrdiff_t(output.size()))return 4;
    std::cout.write(output.data(),written);
    return !std::cout;
}
