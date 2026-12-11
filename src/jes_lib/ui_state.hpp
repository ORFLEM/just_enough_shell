#pragma once
#include <nlohmann/json.hpp>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace JES {
class UiState {
public:
    using Json=nlohmann::json;
    using Path=std::filesystem::path;
    explicit UiState(Path f=location()):file_(std::move(f)){}
    static Path location() {
        if (const char* x=std::getenv("XDG_STATE_HOME");x && Path(x).is_absolute())
            return Path(x)/"JES/ui-state.json";
        if (const char* h=std::getenv("HOME");h && *h) return Path(h)/".local/state/JES/ui-state.json";
        return {};
    }
    Json load() const {
        if (file_.empty()) return Json::object();
        const int fd=::open(file_.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
        if (fd<0) return Json::object();
        struct stat st{};
        char buf[8193];
        const auto n=::fstat(fd,&st)==0 && S_ISREG(st.st_mode) && st.st_size<=8192
            ? ::read(fd,buf,sizeof(buf)) : -1;
        ::close(fd);
        if (n<0 || n>8192) return Json::object();
        auto j=Json::parse(buf,buf+n,nullptr,false);
        if (!j.is_object() || j.find("version")==j.end() || j["version"]!=1) return Json::object();
        return j;
    }
    static bool yes(const Json& j,const char* key) {
        const auto v=j.find(key); return v!=j.end() && v->is_boolean() && *v==true;
    }
    static std::string text(const Json& j,const char* key) {
        const auto v=j.find(key);
        if (v!=j.end() && v->is_string()) {
            auto s=v->get<std::string>();
            if (s.size()<=128) return s;
        }
        return {};
    }
    void save(Json state) {
        if (file_.empty()) return;
        state["version"]=1;
        if (state==saved_) return;
        std::error_code ec;
        std::filesystem::create_directories(file_.parent_path(),ec);
        if (ec) return;
        auto temp=file_.string()+".XXXXXX";
        const int fd=::mkstemp(temp.data());
        if (fd<0) return;
        const auto data=state.dump()+"\n";
        size_t used=0;
        while (used<data.size()) {
            const auto n=::write(fd,data.data()+used,data.size()-used);
            if (n<0 && errno==EINTR) continue;
            if (n<=0) break;
            used+=static_cast<size_t>(n);
        }
        const bool ok=used==data.size() && ::fsync(fd)==0;
        ::close(fd);
        if (ok && ::rename(temp.c_str(),file_.c_str())==0) saved_=std::move(state);
        else ::unlink(temp.c_str());
    }
private:
    Path file_;
    Json saved_;
};
}
