#pragma once

#include <dlfcn.h>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace JES::aura {

// Optional at runtime so the same binary also works on systems without journald.
struct sd_journal;
class Journal {
public:
    using Clock = std::chrono::steady_clock;
    Journal() {
#ifdef JES_SYSTEMD_LIBRARY
        library_ = dlopen(JES_SYSTEMD_LIBRARY, RTLD_LOCAL | RTLD_NOW);
#else
        library_ = dlopen("libsystemd.so.0", RTLD_LOCAL | RTLD_NOW);
#endif
        if (!library_) return;
        if (!(load(open_, "sd_journal_open") && load(close_, "sd_journal_close") &&
              load(match_, "sd_journal_add_match") && load(disjunction_, "sd_journal_add_disjunction") &&
              load(seek_, "sd_journal_seek_tail") && load(previous_, "sd_journal_previous") &&
              load(next_, "sd_journal_next") && load(process_, "sd_journal_process") &&
              load(data_, "sd_journal_get_data") && load(threshold_, "sd_journal_set_data_threshold")) ||
            open_(&journal_, 1) < 0) return; // SD_JOURNAL_LOCAL_ONLY
        if (threshold_(journal_, 4096) < 0 || match(journal_, "_TRANSPORT=kernel") < 0 ||
            disjunction_(journal_) < 0 || match(journal_, "MESSAGE_ID=d9b373ed55a64feb8242e02dbe79a49c") < 0 ||
            seek_(journal_) < 0 || previous_(journal_) < 0) {
            close_(journal_);
            journal_ = nullptr;
        }
    }
    Journal(const Journal&) = delete;
    Journal& operator=(const Journal&) = delete;
    ~Journal() {
        if (journal_) close_(journal_);
        if (library_) dlclose(library_);
    }

    static int flashes(std::string_view transport, std::string_view priority,
                       std::string_view id, std::string_view unit, int priority_max,
                       const std::vector<std::string>& services) {
        if (transport == "kernel") {
            if (priority.empty()) return 0;
            int value = -1;
            const auto [end, ec] = std::from_chars(priority.data(), priority.data()+priority.size(), value);
            return ec == std::errc{} && end == priority.data()+priority.size() && value >= 0 &&
                   value <= priority_max ? 3 : 0;
        }
        if (transport != "journal" || id != "d9b373ed55a64feb8242e02dbe79a49c" ||
            !unit.ends_with(".service")) return 0;
        for (const auto& service : services)
            if (unit == service || (service.find('.') == std::string::npos && unit == service+".service"))
                return 2;
        return 0;
    }

    int sample(int priority, const std::vector<std::string>& services, int dedup_seconds) {
        if (!journal_ || process_(journal_) < 0) return 0;
        int result = 0;
        for (int i=0; i<128 && next_(journal_)>0; ++i) {
            auto transport=field("_TRANSPORT"), id=field("MESSAGE_ID"), unit=field("UNIT");
            if (unit.empty()) unit=field("USER_UNIT");
            const int count=flashes(transport,field("PRIORITY"),id,unit,priority,services);
            if (!count) continue;
            const auto key=count==3 ? field("MESSAGE") : unit;
            const auto now=Clock::now();
            if (dedup_seconds && !key.empty()) {
                auto& recent=count==3?kernel_:services_;
                if (const auto it=recent.find(key);it!=recent.end() &&
                    now-it->second<std::chrono::seconds(dedup_seconds)) continue;
                if (recent.size()>=256) recent.erase(recent.begin());
                recent[key]=now;
            }
            if (count>result) result=count;
        }
        return result;
    }

private:
    template<class T> bool load(T& f, const char* symbol) {
        f=reinterpret_cast<T>(dlsym(library_,symbol)); return f!=nullptr;
    }
    int match(sd_journal* j, std::string_view s) { return match_(j,s.data(),s.size()); }
    std::string field(const char* field_name) {
        const void* bytes=nullptr; size_t len=0;
        if (data_(journal_,field_name,&bytes,&len)<0 || !bytes) return {};
        const std::string_view pair(static_cast<const char*>(bytes),len);
        const auto eq=pair.find('=');
        return eq!=pair.npos ? std::string(pair.substr(eq+1)) : std::string{};
    }
    void* library_=nullptr;
    sd_journal* journal_=nullptr;
    int (*open_)(sd_journal**,int)=nullptr;
    void (*close_)(sd_journal*)=nullptr;
    int (*match_)(sd_journal*,const void*,size_t)=nullptr;
    int (*disjunction_)(sd_journal*)=nullptr;
    int (*seek_)(sd_journal*)=nullptr;
    int (*previous_)(sd_journal*)=nullptr;
    int (*next_)(sd_journal*)=nullptr;
    int (*process_)(sd_journal*)=nullptr;
    int (*data_)(sd_journal*,const char*,const void**,size_t*)=nullptr;
    int (*threshold_)(sd_journal*,size_t)=nullptr;
    std::map<std::string,Clock::time_point> kernel_,services_;
};
}
