#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

namespace JES::aura {

class ResourceSensors {
    using Counter=std::pair<std::uint64_t,std::uint64_t>;
    std::optional<Counter> previous_;
    bool nvml_initialized_=false;
    void* nvml_=nullptr;
    using Device=void*;
    struct Utilization { unsigned gpu,memory; };
    int (*shutdown_)()=nullptr;
    int (*count_)(unsigned*)=nullptr;
    int (*handle_)(unsigned,Device*)=nullptr;
    int (*use_)(Device,Utilization*)=nullptr;

    template<class P> P symbol(const char* name) const {return reinterpret_cast<P>(dlsym(nvml_,name));}
    void initialize_nvml() {
        nvml_initialized_=true;
        for(const auto* path:{"libnvidia-ml.so.1","/run/opengl-driver/lib/libnvidia-ml.so.1"}) {
            nvml_=dlopen(path,RTLD_NOW|RTLD_LOCAL);
            if(nvml_)break;
        }
        if(!nvml_)return;
        const auto init=symbol<int(*)()>("nvmlInit_v2");
        shutdown_=symbol<int(*)()>("nvmlShutdown");
        count_=symbol<int(*)(unsigned*)>("nvmlDeviceGetCount_v2");
        handle_=symbol<int(*)(unsigned,Device*)>("nvmlDeviceGetHandleByIndex_v2");
        use_=symbol<int(*)(Device,Utilization*)>("nvmlDeviceGetUtilizationRates");
        if(!init||!shutdown_||!count_||!handle_||!use_||init()!=0) {
            dlclose(nvml_);nvml_=nullptr;
        }
    }

    static bool card_name(std::string_view value) {
        return value.starts_with("card")&&value.size()>4&&
            std::ranges::all_of(value.substr(4),[](char c){return c>='0'&&c<='9';});
    }
    // Never wake a runtime-suspended discrete card merely to sample its load.
    static bool active(const std::filesystem::path& device) {
        std::ifstream f(device/"power/runtime_status");
        std::string status;
        return !(f>>status)||status=="active"||status=="unsupported";
    }
public:
    ResourceSensors()=default;
    ResourceSensors(const ResourceSensors&)=delete;
    ResourceSensors& operator=(const ResourceSensors&)=delete;
    ~ResourceSensors(){
        if(nvml_){shutdown_();dlclose(nvml_);}
    }

    std::optional<double> cpu(const std::filesystem::path& proc="/proc") {
        std::ifstream f(proc/"stat");
        std::string name;
        std::array<std::uint64_t,8> fields{};
        bool valid=bool(f>>name)&&name=="cpu";
        if(valid)for(auto& x:fields)if(!(f>>x)){valid=false;break;}
        if(!valid){previous_.reset();return std::nullopt;}
        Counter current{0,fields[3]+fields[4]};
        for(auto x:fields)current.first+=x; // exclude guest fields, already counted in user/nice
        const auto old=previous_;
        previous_=current;
        if(!old||current.first<=old->first||current.second<old->second)return std::nullopt;
        const auto dt=current.first-old->first,di=current.second-old->second;
        if(di>dt)return std::nullopt;
        return 100.0*double(dt-di)/double(dt);
    }

    std::optional<unsigned> gpu(const std::filesystem::path& drm="/sys/class/drm",bool allow_nvml=true) {
        namespace fs=std::filesystem;
        std::optional<unsigned> best;
        auto update=[&](unsigned percent){
            if(percent<=100 && (!best||percent>*best))best=percent;
        };
        bool awake_nvidia=false, sleeping_nvidia=false;
        std::error_code ec;
        for(fs::directory_iterator it(drm,ec),end;!ec&&it!=end;it.increment(ec)){
            if(!card_name(it->path().filename().string()))continue;
            const auto device=it->path()/"device";
            std::string vendor;
            std::ifstream(device/"vendor")>>vendor;
            const bool nvidia=vendor=="0x10de";
            const bool awake=active(device);
            sleeping_nvidia|=nvidia&&!awake;
            if(!awake)continue;
            awake_nvidia|=nvidia;
            unsigned percent=101;
            if(std::ifstream(device/"gpu_busy_percent")>>percent)update(percent);
        }
        if(allow_nvml&&awake_nvidia&&!sleeping_nvidia){
            if(!nvml_initialized_)initialize_nvml();
            if(nvml_){
                unsigned n=0;
                // Query NVML only when all visible NVIDIA DRM cards are awake; do not enumerate hidden/offload-only GPUs
                // on mixed-vendor machines just because the NVML library is installed.
                if(!count_(&n)&&n==1){Device device=nullptr;Utilization v{};if(!handle_(0,&device)&&!use_(device,&v))update(v.gpu);}
            }
        }
        return best;
    }
};

inline bool overload(std::optional<double> sample,unsigned threshold,bool previously_active) {
    // Separate enter and exit thresholds avoid flashing at a single boundary.
    const auto release=threshold>5?threshold-5:0;
    return sample&&*sample>=double(previously_active?release:threshold);
}
}
