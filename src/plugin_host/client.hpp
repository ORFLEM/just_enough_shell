#pragma once
#include <nlohmann/json.hpp>
#include <spawn.h>
#include <algorithm>
#include <sys/socket.h>
#include <sys/wait.h>
#include <poll.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <chrono>
#include <filesystem>
#include <future>
#include <optional>
#include <string>
#include <vector>

extern char** environ;
namespace JES::isolated_panel {
using Json=nlohmann::json;
using Clock=std::chrono::steady_clock;
// Compatibility: a plain v1 rows response still renders exactly as before.
struct Field { std::string placeholder,value; bool password=false; };
struct Row { std::string text,action; std::optional<Field> field; };
struct Line { std::string text,role,style; bool operator==(const Line&) const=default; };
struct Composer {
    std::string placeholder,action,send_label,value,revision;
    bool enabled=true;
};
struct Result {
    std::vector<Row> rows;
    bool ok=false;
    std::vector<Line> timeline;
    std::optional<Composer> composer;
    int refresh_ms=0;
    bool scroll_to_end=false, rich=false;
};
inline bool token(std::string_view s) {
    return s.size()<=48 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==s.npos;
}
inline bool text_field(const Json& o,const char* key,std::string& value,std::size_t limit,bool required=false) {
    const auto item=o.find(key);
    if(item==o.end())return !required;
    if(!item->is_string())return false;
    const auto& text=item->get_ref<const std::string&>();
    if(text.size()>limit || text.find(char(0))!=text.npos)return false;
    value=text;
    return true;
}
inline Result decode(const std::string& data) {
    auto root=Json::parse(data,nullptr,false);
    if(!root.is_object()||!root.contains("rows")||!root["rows"].is_array()||root["rows"].size()>24) return {};
    Result result;
    for(const auto& row:root["rows"]) {
        Row x;
        if(!row.is_object()||!text_field(row,"text",x.text,384,true)||
           !text_field(row,"action",x.action,48)||!token(x.action))return {};
        if(const auto f=row.find("field");f!=row.end()) {
            Field field;
            if(x.action.empty()||!f->is_object()||!text_field(*f,"placeholder",field.placeholder,180)||
               !text_field(*f,"value",field.value,4096))return {};
            if(const auto pass=f->find("password");pass!=f->end()) {
                if(!pass->is_boolean())return {};
                field.password=pass->get<bool>();
            }
            if(field.password&&!field.value.empty())return {};
            x.field=std::move(field);
            result.rich=true;
        }
        result.rows.push_back(std::move(x));
    }
    if(const auto rows=root.find("timeline");rows!=root.end()) {
        if(!rows->is_array()||rows->size()>48)return {};
        result.rich=true;
        for(const auto& row:*rows) {
            Line line;
            if(!row.is_object()||!text_field(row,"text",line.text,1200,true)||
               !text_field(row,"role",line.role,24)||!text_field(row,"style",line.style,24)||
               !token(line.role)||!token(line.style))return {};
            result.timeline.push_back(std::move(line));
        }
    }
    if(const auto item=root.find("composer");item!=root.end()&&!item->is_null()) {
        Composer composer;
        if(!item->is_object()||!text_field(*item,"placeholder",composer.placeholder,180)||
           !text_field(*item,"value",composer.value,4096)||!text_field(*item,"revision",composer.revision,48)||
           !text_field(*item,"send_label",composer.send_label,80)||
           !text_field(*item,"action",composer.action,48,true)||composer.action.empty()||!token(composer.action))return {};
        if(const auto c=item->find("enabled");c!=item->end()) {
            if(!c->is_boolean())return {};
            composer.enabled=c->get<bool>();
        }
        result.rich=true;
        result.composer=std::move(composer);
    }
    if(const auto poll=root.find("refresh_ms");poll!=root.end()) {
        if(!poll->is_number_integer())return {};
        const auto ms=poll->get<double>();
        if(ms<0 || ms>60000)return {};
        if(ms>0)result.refresh_ms=std::max(450,int(ms));
    }
    if(const auto follow=root.find("scroll_to_end");follow!=root.end()) {
        if(!follow->is_boolean())return {};
        result.scroll_to_end=follow->get<bool>();
    }
    result.ok=true;return result;
}
inline Result run(const std::filesystem::path& source_dir,const std::string& source,
                  const std::string& request,const std::filesystem::path& executable={}) {
    if(request.empty()||request.size()>65536)return {};
    std::error_code ec;
    auto self=std::filesystem::read_symlink("/proc/self/exe",ec);
    if(executable.empty() && ec)return {};
    auto exe=executable.empty()?(self.parent_path()/"jes-plugin-host").string():executable.string();
    auto dir=source_dir.string();
    auto file=source;
    char flag[]="--source";
    char* argv[]={exe.data(),flag,dir.data(),file.data(),nullptr};
    int fds[2];
    if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,fds)<0)return {};
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions)!=0){close(fds[0]);close(fds[1]);return {};}
    int fd=open("/dev/null",O_WRONLY|O_CLOEXEC);
    int err=posix_spawn_file_actions_adddup2(&actions,fds[1],STDIN_FILENO);
    if(!err)err=posix_spawn_file_actions_adddup2(&actions,fds[1],STDOUT_FILENO);
    if(!err&&fd>=0)err=posix_spawn_file_actions_adddup2(&actions,fd,STDERR_FILENO);
#if defined(__GLIBC__) && defined(__GLIBC_PREREQ)
# if __GLIBC_PREREQ(2, 34)
    if(!err)err=posix_spawn_file_actions_addclosefrom_np(&actions,3);
# endif
#endif
    pid_t pid{};
    posix_spawnattr_t attr;
    const auto init=posix_spawnattr_init(&attr);
    if(!err)err=init;
    if(!err)err=posix_spawnattr_setpgroup(&attr,0);
    if(!err)err=posix_spawnattr_setflags(&attr,POSIX_SPAWN_SETPGROUP);
    if(!err)err=posix_spawn(&pid,exe.c_str(),&actions,&attr,argv,environ);
    if(!init)posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    if(fd>=0)close(fd);
    close(fds[1]);
    if(err){close(fds[0]);return {};}
    auto until=Clock::now()+std::chrono::seconds(35);
    auto ready=[&](short flags){
        pollfd io{fds[0],flags,0};
        const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(until-Clock::now()).count();
        return ms>0&&poll(&io,1,int(ms))>0;
    };
    bool ok=true;
    for(size_t at=0;at<request.size();) {
        if(!ready(POLLOUT)){ok=false;break;}
        const auto n=send(fds[0],request.data()+at,request.size()-at,MSG_DONTWAIT|MSG_NOSIGNAL);
        if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
        if(n<=0){ok=false;break;}
        at+=size_t(n);
    }
    shutdown(fds[0],SHUT_WR);
    std::string output;
    if(ok)for(;;) {
        if(!ready(POLLIN)){ok=false;break;}
        char buf[4096];
        auto n=recv(fds[0],buf,sizeof(buf),MSG_DONTWAIT);
        if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
        if(n<0||output.size()+size_t(n)>65536){ok=false;break;}
        if(!n)break;
        output.append(buf,size_t(n));
    }
    close(fds[0]);
    int status=0;
    pid_t waited=0;
    while(Clock::now()<until && (waited=waitpid(pid,&status,WNOHANG))==0 && ok)
        usleep(1000);
    if(waited==0) {
        kill(-pid,SIGKILL);
        while(waitpid(pid,&status,0)<0&&errno==EINTR){}
        return {};
    }
    return ok&&waited==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0?decode(output):Result{};
}
}
