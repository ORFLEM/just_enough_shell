#pragma once

// A single request to a packaged executable, using only explicitly provided
// resources. No fallback to running the package outside bubblewrap.
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/memfd.h>
#include <linux/seccomp.h>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

namespace JES::mvp {

enum class BackendStatus {
    success,
    invalid_package,
    invalid_request,
    denied_capability,
    unavailable,
    timeout,
    failed,
    invalid_response,
};

struct BackendResult {
    BackendStatus status;
    nlohmann::json response;
    bool ok() const { return status==BackendStatus::success; }
};

struct BackendReadGrant {
    std::string name;
    int fd=-1; // Read-only fd selected by the host; not a path sent by the package.
};

struct BackendPolicy {
    std::vector<std::string> requested;
    std::vector<BackendReadGrant> read_files;
    std::vector<std::filesystem::path> runtime_roots; // Trusted package closure only.
    std::filesystem::path bubblewrap; // Trusted configured executable, never from manifest.
    std::size_t max_request_bytes=65536; // Only the trusted evaluator may raise this.
    std::size_t max_response_bytes=65536; // Trusted cap; hard upper bound 256 KiB.
};

namespace backend_detail {

inline constexpr std::size_t max_grant=1<<20, max_grants=8;
inline constexpr int pass_fds_begin=64;
struct Fd {
    int value=-1;
    explicit Fd(int fd=-1):value(fd){}
    Fd(const Fd&)=delete;
    Fd& operator=(const Fd&)=delete;
    Fd(Fd&& other) noexcept: value(other.value){other.value=-1;}
    ~Fd(){ if(value>=0)close(value); }
    int get() const {return value;}
    bool valid() const {return value>=0;}
};

inline bool token(std::string_view s) {
    return !s.empty() && s.size()<=80 && s!="." && s!=".."
        && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==s.npos;
}
inline bool write_all(int fd,const void* bytes,std::size_t size) {
    const auto* p=static_cast<const char*>(bytes);
    while(size) {
        const auto n=write(fd,p,size);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return false;
        p+=n; size-=static_cast<std::size_t>(n);
    }
    return true;
}
inline Fd sealed_fd(const char* label,const void* p,std::size_t n) {
#ifdef SYS_memfd_create
    Fd fd(static_cast<int>(syscall(SYS_memfd_create,label,MFD_CLOEXEC|MFD_ALLOW_SEALING)));
    if(!fd.valid() || !write_all(fd.get(),p,n) || lseek(fd.get(),0,SEEK_SET)!=0 ||
       fcntl(fd.get(),F_ADD_SEALS,F_SEAL_WRITE|F_SEAL_GROW|F_SEAL_SHRINK|F_SEAL_SEAL)<0) return Fd{};
    return Fd(fcntl(fd.get(),F_DUPFD_CLOEXEC,pass_fds_begin));
#else
    (void)label; (void)p; (void)n;
    return Fd{};
#endif
}
inline Fd snapshot(int source) {
    const auto flags=fcntl(source,F_GETFL);
    struct stat s{};
    if(flags<0 || (flags&O_ACCMODE)!=O_RDONLY || fstat(source,&s)<0 ||
       !S_ISREG(s.st_mode) || s.st_size<0 || s.st_size>static_cast<off_t>(max_grant)) return Fd{};
    std::vector<char> bytes(static_cast<std::size_t>(s.st_size));
    for(std::size_t at=0;at<bytes.size();) {
        const auto n=pread(source,bytes.data()+at,bytes.size()-at,static_cast<off_t>(at));
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return Fd{};
        at+=static_cast<std::size_t>(n);
    }
    return sealed_fd("jes-grant",bytes.data(),bytes.size());
}
inline Fd syscall_filter() {
#if defined(__x86_64__)
    constexpr std::uint32_t arch=AUDIT_ARCH_X86_64;
#elif defined(__aarch64__)
    constexpr std::uint32_t arch=AUDIT_ARCH_AARCH64;
#else
    return Fd{};
#endif
#if defined(__x86_64__) || defined(__aarch64__)
    std::vector<sock_filter> code{
        BPF_STMT(BPF_LD|BPF_W|BPF_ABS,offsetof(seccomp_data,arch)),
        BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K,arch,1,0),
        BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_KILL_PROCESS),
        BPF_STMT(BPF_LD|BPF_W|BPF_ABS,offsetof(seccomp_data,nr)),
    };
#if defined(__x86_64__)
    code.push_back(BPF_JUMP(BPF_JMP|BPF_JSET|BPF_K,0x40000000u,0,1)); // x32 ABI not supported.
    code.push_back(BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_KILL_PROCESS));
#endif
    const auto deny=[&](std::uint32_t nr) {
        code.push_back(BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K,nr,0,1));
        code.push_back(BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_ERRNO|EPERM));
    };
    // This first runner permits sequential executables only. In particular,
    // a package cannot fork a process pool, open a socket, or alter namespaces.
#ifdef SYS_fork
    deny(SYS_fork);
#endif
#ifdef SYS_vfork
    deny(SYS_vfork);
#endif
    deny(SYS_clone);
#ifdef SYS_clone3
    deny(SYS_clone3);
#endif
    deny(SYS_socket);
    deny(SYS_socketpair);
    deny(SYS_unshare);
    deny(SYS_setns);
    deny(SYS_mount);
    deny(SYS_ptrace);
    deny(SYS_keyctl);
#ifdef SYS_add_key
    deny(SYS_add_key);
#endif
#ifdef SYS_request_key
    deny(SYS_request_key);
#endif
#ifdef SYS_bpf
    deny(SYS_bpf);
#endif
#ifdef SYS_perf_event_open
    deny(SYS_perf_event_open);
#endif
#ifdef SYS_userfaultfd
    deny(SYS_userfaultfd);
#endif
#ifdef SYS_io_uring_setup
    deny(SYS_io_uring_setup);
#endif
    code.push_back(BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_ALLOW));
    return sealed_fd("jes-backend-seccomp",code.data(),code.size()*sizeof(code.front()));
#endif
}

inline BackendResult run(const std::filesystem::path& package,std::string_view entry,
                         const nlohmann::json& request,const BackendPolicy& policy,
                         std::chrono::milliseconds timeout) {
    using namespace std::chrono;
    if(!request.is_object() || timeout<=milliseconds::zero()) return {BackendStatus::invalid_request,{}};
    timeout=std::min(timeout,milliseconds(10000));
    const auto max_output=std::clamp<std::size_t>(policy.max_response_bytes,1,262144);
    if(!token(entry)) return {BackendStatus::invalid_package,{}};
    std::error_code ec;
    auto root=std::filesystem::canonical(package,ec);
    if(ec || root==root.root_path() || root.string().find('\0')!=std::string::npos ||
       !std::filesystem::is_directory(root,ec)) return {BackendStatus::invalid_package,{}};
    const auto executable=root/std::filesystem::path(entry);
    struct stat exec_stat{};
    if(lstat(executable.c_str(),&exec_stat)<0 || !S_ISREG(exec_stat.st_mode) || !(exec_stat.st_mode&0111))
        return {BackendStatus::invalid_package,{}};
    if(policy.read_files.size()>max_grants || policy.requested.size()>32)
        return {BackendStatus::denied_capability,{}};
    for(const auto& capability:policy.requested)
        if(capability!="fs.read") return {BackendStatus::denied_capability,{}};
    if(!policy.read_files.empty() &&
       std::ranges::find(policy.requested,"fs.read")==policy.requested.end())
        return {BackendStatus::denied_capability,{}};

    std::string input;
    try { input=request.dump(-1,' ',false,nlohmann::json::error_handler_t::strict); }
    catch(...) {return {BackendStatus::invalid_request,{}};}
    if(input.size()>std::clamp<std::size_t>(policy.max_request_bytes,1,262144)) return {BackendStatus::invalid_request,{}};
    const auto bwrap=policy.bubblewrap.empty()?std::filesystem::path("/usr/bin/bwrap"):policy.bubblewrap;
    if(!bwrap.is_absolute() || bwrap.string().find('\0')!=std::string::npos || access(bwrap.c_str(),X_OK)!=0)
        return {BackendStatus::unavailable,{}};

    auto filter=syscall_filter();
    if(!filter.valid()) return {BackendStatus::unavailable,{}};
    std::vector<Fd> granted;
    granted.reserve(policy.read_files.size());
    std::vector<std::string> names;
    for(const auto& grant:policy.read_files) {
        if(!token(grant.name) || std::ranges::find(names,grant.name)!=names.end())
            return {BackendStatus::denied_capability,{}};
        auto fd=snapshot(grant.fd);
        if(!fd.valid()) return {BackendStatus::denied_capability,{}};
        granted.push_back(std::move(fd));
        names.push_back(grant.name);
    }
    std::vector<std::string> args{
        bwrap.string(),"--unshare-user","--disable-userns","--assert-userns-disabled",
        "--unshare-pid","--unshare-ipc","--unshare-net","--unshare-uts","--unshare-cgroup-try",
        "--new-session","--die-with-parent","--clearenv","--cap-drop","ALL",
        "--dev","/dev","--remount-ro","/dev","--size","16777216","--tmpfs","/tmp",
        "--dir","/nix/store","--dir","/grants",
        "--ro-bind",root.string(),"/plugin",
        "--setenv","HOME","/tmp","--setenv","TMPDIR","/tmp","--setenv","LANG","C.UTF-8",
        "--chdir","/plugin","--seccomp","3",
    };
    if(policy.runtime_roots.size()>256) return {BackendStatus::unavailable,{}};
    std::string library_dirs;
    for(const auto& store:policy.runtime_roots) {
        // Mount only host-selected immutable Nix store closure roots, never
        // the entire store nor a mutable/configured path supplied by a plugin.
        if(store.parent_path()!="/nix/store" || store.filename().string().find(char{0})!=std::string::npos ||
           std::filesystem::canonical(store,ec)!=store || ec) return {BackendStatus::unavailable,{}};
        args.insert(args.end(),{"--ro-bind",store.string(),store.string()});
        for(const auto* suffix:{"/lib","/lib64"}) {
            if(!library_dirs.empty())library_dirs.push_back(':');
            library_dirs+=store.string()+suffix;
        }
    }
    if(!library_dirs.empty()) args.insert(args.end(),{"--setenv","LD_LIBRARY_PATH",std::move(library_dirs)});
    for(std::size_t i=0;i<names.size();++i)
        args.insert(args.end(),{"--perms","0400","--ro-bind-data",std::to_string(i+4),"/grants/"+names[i]});
    args.insert(args.end(),{"--remount-ro","/","--","/plugin/"+std::string(entry)});
    std::vector<char*> argv;
    for(auto& arg:args) argv.push_back(arg.data());
    argv.push_back(nullptr);
    std::array<char*,1> empty_env{nullptr};
    int endpoints[2];
    if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,endpoints)<0) return {BackendStatus::unavailable,{}};
    Fd host(endpoints[0]), slave(endpoints[1]);
    Fd io(fcntl(slave.get(),F_DUPFD_CLOEXEC,pass_fds_begin));
    Fd null(open("/dev/null",O_WRONLY|O_CLOEXEC));
    if(!io.valid() || !null.valid() || fcntl(host.get(),F_SETFL,O_NONBLOCK)<0)
        return {BackendStatus::unavailable,{}};

    const auto pid=fork();
    if(pid<0) return {BackendStatus::unavailable,{}};
    if(pid==0) {
        // This is a multithreaded caller: no allocation or C++ unwinding
        // after fork. Child bootstrap errors fail closed.
        if(setpgid(0,0)<0 || prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0)<0 ||
           dup2(io.get(),0)<0 || dup2(io.get(),1)<0 || dup2(null.get(),2)<0 ||
           dup2(filter.get(),3)<0) _exit(125);
        for(std::size_t i=0;i<granted.size();++i)
            if(dup2(granted[i].get(),static_cast<int>(i+4))<0) _exit(125);
#ifdef SYS_close_range
        if(syscall(SYS_close_range,static_cast<unsigned>(granted.size()+4),~0U,0)<0) _exit(125);
#else
        _exit(125);
#endif
        const rlimit as{384UL<<20,384UL<<20}, cpu{10,10}, zero{0,0},
            open_max{128,128}, file_max{4UL<<20,4UL<<20};
        if(setrlimit(RLIMIT_AS,&as)<0 || setrlimit(RLIMIT_CPU,&cpu)<0 ||
           setrlimit(RLIMIT_CORE,&zero)<0 || setrlimit(RLIMIT_FSIZE,&file_max)<0 ||
           setrlimit(RLIMIT_NOFILE,&open_max)<0) _exit(125);
        execve(bwrap.c_str(),argv.data(),empty_env.data());
        _exit(125);
    }
    close(slave.value);slave.value=-1;
    close(io.value);io.value=-1;
    const auto deadline=steady_clock::now()+timeout;
    const auto wait_for=[&](short flags) {
        while(steady_clock::now()<deadline) {
            const auto time_left=ceil<milliseconds>(deadline-steady_clock::now()).count();
            if(time_left<=0) break;
            pollfd p{host.get(),flags,0};
            const auto n=poll(&p,1,static_cast<int>(time_left));
            if(n<0 && errno==EINTR) continue;
            return n>0;
        }
        return false;
    };
    BackendStatus fail=BackendStatus::success;
    for(std::size_t at=0;at<input.size();) {
        if(!wait_for(POLLOUT)) {fail=BackendStatus::timeout;break;}
        const auto n=send(host.get(),input.data()+at,input.size()-at,MSG_NOSIGNAL);
        if(n<0 && (errno==EINTR || errno==EAGAIN)) continue;
        if(n<=0) {fail=BackendStatus::failed;break;}
        at+=static_cast<std::size_t>(n);
    }
    shutdown(host.get(),SHUT_WR);
    std::string output;
    if(fail==BackendStatus::success) for(;;) {
        if(!wait_for(POLLIN)) {fail=BackendStatus::timeout;break;}
        std::array<char,4096> buf{};
        const auto n=recv(host.get(),buf.data(),buf.size(),0);
        if(n<0 && (errno==EINTR || errno==EAGAIN)) continue;
        if(n<0 || output.size()+static_cast<std::size_t>(n)>max_output) {
            fail=BackendStatus::invalid_response;break;
        }
        if(!n) break;
        output.append(buf.data(),static_cast<std::size_t>(n));
    }
    int status{};
    pid_t waited{};
    if(fail==BackendStatus::success) while(steady_clock::now()<deadline) {
        waited=waitpid(pid,&status,WNOHANG);
        if(waited<0 && errno==EINTR)continue;
        if(waited!=0) break;
        poll(nullptr,0,1);
    }
    if(waited==0) {
        // Kill both the process group and leader (including a bootstrap
        // that failed before setpgid). bwrap's PID namespace then dies.
        kill(-pid,SIGKILL);
        kill(pid,SIGKILL);
        while(waitpid(pid,&status,0)<0 && errno==EINTR) {}
        return {fail==BackendStatus::success?BackendStatus::timeout:fail,{}};
    }
    if(waited!=pid || !WIFEXITED(status) || WEXITSTATUS(status)!=0)
        return {BackendStatus::failed,{}};
    try {
        std::size_t events=0;
        const auto limit=[&](int depth,nlohmann::json::parse_event_t,const nlohmann::json&) {
            if(depth>32 || ++events>32768) throw BackendStatus::invalid_response;
            return true;
        };
        auto parsed=nlohmann::json::parse(output,limit,false);
        if(parsed.is_object()) return {BackendStatus::success,std::move(parsed)};
    } catch(...) {}
    return {BackendStatus::invalid_response,{}};
}
} // namespace backend_detail

inline BackendResult run_backend(const std::filesystem::path& package,std::string_view entry,
                                 const nlohmann::json& request,const BackendPolicy& policy={},
                                 std::chrono::milliseconds timeout=std::chrono::milliseconds(2000)) {
    return backend_detail::run(package,entry,request,policy,timeout);
}
} // namespace JES::mvp
