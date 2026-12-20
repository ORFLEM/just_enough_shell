#pragma once

// A narrow transport for the host, never called inside the plugin sandbox.
// Only use owner_port from the locally approved plugin record.
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <array>
#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <nlohmann/json.hpp>

namespace JES::mvp {
namespace model_detail {
using Json=nlohmann::json;
inline Json error(const char* message) {
    return {{"ok",false},{"error",message}};
}
struct Fd {
    int value=-1;
    ~Fd(){close_now();}
    void close_now(){if(value>=0)::close(value);value=-1;}
};

struct Child {
    pid_t pid;
    ~Child() {
        if(pid<=0)return;
        kill(pid,SIGKILL);
        while(waitpid(pid,nullptr,0)<0 && errno==EINTR){}
    }
};

using StreamSink=std::function<bool(std::string_view)>;
inline Json exchange(unsigned port,std::string_view path,const std::string& body,
    const std::atomic_bool* canceled,const StreamSink& stream={}) {
    using namespace std::chrono;
    const auto stopped=[canceled]{return canceled && canceled->load(std::memory_order_relaxed);};
#ifdef JES_PACKAGED_CURL
    const char* exe=JES_PACKAGED_CURL;
#else
    const char* exe="/usr/bin/curl";
#endif
    if(access(exe,X_OK)<0)return error("Trusted curl executable unavailable");
    // -q must be first: never load .curlrc. Use the owner-approved literal endpoint, no
    // redirects, proxy, shell, config files, authentication or inherited env.
    if(stopped())return error("Local request canceled");
    std::vector<std::string> args{exe,"-q","--silent","--ipv4","--http1.1",
        "--proto","=http","--proxy","","--noproxy","*","--max-redirs","0",
        "--connect-timeout","1.5","--max-time",stream?"60":"25","--max-filesize","262144",
        "--header","Content-Type: application/json","--header","Expect:","--request","POST",
        "--data-binary","@-"};
    if(stream) args.insert(args.end(),{"--no-buffer","--include","--header","Accept: application/x-ndjson"});
    else args.insert(args.end(),{"--write-out","\n%{http_code}"});
    args.push_back("--");
    args.push_back("http://127.0.0.1:"+std::to_string(port)+std::string(path));
    std::vector<char*> argv;
    for(auto& arg:args)argv.push_back(arg.data());
    argv.push_back(nullptr);
    std::array<char*,1> env{nullptr};
    int endpoints[2];
    if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,endpoints)<0)
        return error("Model transport unavailable");
    Fd host{endpoints[0]},child{endpoints[1]};
    Fd io{fcntl(child.value,F_DUPFD_CLOEXEC,10)},
        null{open("/dev/null",O_WRONLY|O_CLOEXEC)};
    if(io.value<0 || null.value<0 || fcntl(host.value,F_SETFL,O_NONBLOCK)<0)
        return error("Model transport unavailable");
    Child process{fork()};
    if(process.pid<0)return error("Model transport unavailable");
    if(process.pid==0) {
        if(prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0)<0 ||
           dup2(io.value,0)<0 || dup2(io.value,1)<0 || dup2(null.value,2)<0) _exit(125);
#ifdef SYS_close_range
        if(syscall(SYS_close_range,3u,~0u,0)<0) _exit(125);
#else
        _exit(125);
#endif
        const rlimit no_core{0,0};
        if(setrlimit(RLIMIT_CORE,&no_core)<0) _exit(125);
        execve(exe,argv.data(),env.data());
        _exit(125);
    }
    child.close_now();
    io.close_now();
    const auto deadline=steady_clock::now()+seconds(stream?61:26);
    const auto wait_for=[&](short flags) {
        while(!stopped() && steady_clock::now()<deadline) {
            pollfd p{host.value,flags,0};
            const auto n=poll(&p,1,50);
            if(n>0)return true;
            if(n<0 && errno!=EINTR)return false;
        }
        return false;
    };
    const auto interrupted=[&]{return error(stopped()?"Model request canceled":"Local model unavailable");};
    for(std::size_t offset=0;offset<body.size();) {
        if(!wait_for(POLLOUT))return interrupted();
        const auto n=send(host.value,body.data()+offset,body.size()-offset,MSG_NOSIGNAL);
        if(n<0&&(errno==EINTR||errno==EAGAIN))continue;
        if(n<=0)return interrupted();
        offset+=static_cast<std::size_t>(n);
    }
    shutdown(host.value,SHUT_WR);
    std::string output;
    std::size_t received=0;
    for(;;) {
        if(!wait_for(POLLIN))return interrupted();
        std::array<char,4096> buf{};
        const auto n=recv(host.value,buf.data(),buf.size(),0);
        if(n<0&&(errno==EINTR||errno==EAGAIN))continue;
        if(n<0 || received+static_cast<std::size_t>(n)>256*1024+4)
            return error("Local response limit exceeded");
        if(!n)break;
        received+=static_cast<std::size_t>(n);
        if(stream) {
            if(stopped())return interrupted();
            if(!stream(std::string_view(buf.data(),static_cast<std::size_t>(n))))
                return error("Invalid local service response");
        } else output.append(buf.data(),static_cast<std::size_t>(n));
    }
    int status=0;
    for(;;) {
        if(stopped()||steady_clock::now()>=deadline)return interrupted();
        const auto waited=waitpid(process.pid,&status,WNOHANG);
        if(waited<0&&errno==EINTR)continue;
        if(waited==process.pid||waited<0) {
            process.pid=0;
            if(waited<0||!WIFEXITED(status)||WEXITSTATUS(status))return interrupted();
            break;
        }
        poll(nullptr,0,5);
    }
    if(stream)return {{"ok",true}};
    if(!output.ends_with("\n200"))return error("Local model returned a non-success status");
    output.resize(output.size()-4);
    return {{"ok",true},{"body",std::move(output)}};
}
}

// Does not grant plugin networking. Only the exact path below is contacted,
// once per approved bounded request. Cancelling aborts this local transfer;
// it does not assert that a remote model stopped computing.
inline nlohmann::json request_local_model(bool manifest_requested,unsigned owner_port,
    const nlohmann::json& messages,const std::atomic_bool* canceled=nullptr)
{
    using namespace model_detail;
    if(!manifest_requested || owner_port==0 || owner_port>65535)return error("model.chat not granted");
    const auto stopped=[canceled]{return canceled && canceled->load(std::memory_order_relaxed);};
    if(stopped())return error("Model request canceled");
    if(!messages.is_array() || messages.empty() || messages.size()>24)return error("Invalid model messages");
    if(!messages.back().is_object() || messages.back().value("role",Json())!="user")
        return error("The last model message must be from the user");
    Json turns=Json::array();
    std::size_t total=0;
    for(const auto& message:messages) {
        if(!message.is_object() || message.size()!=2 ||
            !message.contains("role") || !message["role"].is_string() ||
            !message.contains("content") || !message["content"].is_string())
            return error("Only plain text model messages are supported");
        const auto& role=message["role"].get_ref<const std::string&>();
        const auto& content=message["content"].get_ref<const std::string&>();
        if((role!="system" && role!="user" && role!="assistant") || content.size()>8192 ||
            content.find(char(0))!=content.npos || total+content.size()>24576)
            return error("Invalid or oversized model messages");
        total+=content.size();
        turns.push_back({{"role",role},{"content",content}});
    }
    const Json request{{"messages",std::move(turns)},{"stream",false},{"max_tokens",512}};
    std::string body;
    try {body=request.dump();}
    catch(const Json::exception&) {return error("Model messages are not valid UTF-8");}
    if(body.size()>32768)return error("Oversized model request");

    const auto transfer=exchange(owner_port,"/v1/chat/completions",body,canceled);
    if(!transfer["ok"].get<bool>())return transfer;
    bool excessive_depth=false;
    const auto response=Json::parse(transfer["body"].get_ref<const std::string&>(),[&](int depth,Json::parse_event_t,Json&) {
        excessive_depth|=depth>32;
        return !excessive_depth;
    },false);
    if(excessive_depth || !response.is_object())return error("Invalid local model response");
    const auto choices=response.find("choices");
    if(choices==response.end() || !choices->is_array() || choices->size()!=1 || !(*choices)[0].is_object())
        return error("Invalid local model response");
    const auto& choice=(*choices)[0];
    const auto message=choice.find("message");
    if(message==choice.end() || !message->is_object())return error("Invalid local model response");
    const auto tools=message->find("tool_calls");
    if((tools!=message->end() && !tools->is_null() && (!tools->is_array() || !tools->empty())) ||
       choice.value("finish_reason",Json())=="tool_calls")
        return error("Model tool calls are not supported");
    const auto text=message->find("content");
    if(text==message->end() || !text->is_string())return error("Invalid local model text");
    const auto& value=text->get_ref<const std::string&>();
    if(value.empty()||value.size()>16384||value.find(char(0))!=value.npos)
        return error("Invalid or oversized local model text");
    return {{"ok",true},{"text",value}};
}
}
