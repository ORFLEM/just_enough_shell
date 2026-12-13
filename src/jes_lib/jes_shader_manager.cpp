#include "jes_shader_manager.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <mutex>
#include <thread>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#include <stdexcept>
#include <map>
extern char** environ;
namespace JES::spectralium {
namespace fs=std::filesystem;
namespace {
using namespace std::chrono_literals;
std::string read(const fs::path& p) { std::ifstream f(p,std::ios::binary); if(!f) throw std::runtime_error("cannot read "+p.string()); std::ostringstream s; s<<f.rdbuf(); if(f.bad()) throw std::runtime_error("read failed: "+p.string()); return s.str(); }
void write(const fs::path& p,const std::string& s) { std::ofstream f(p,std::ios::binary); f.exceptions(std::ios::failbit|std::ios::badbit); f<<s; }
std::string hash(const std::string& s) { uint64_t h=14695981039346656037ULL; for(unsigned char c:s) {h^=c;h*=1099511628211ULL;} std::ostringstream o;o<<std::hex<<h;return o.str(); }
std::string fingerprint(const fs::path& p) { try {return hash(read(p));} catch(...) {return "missing";} }
fs::path cache_dir() { const char* x=std::getenv("XDG_CACHE_HOME"); if(x && fs::path(x).is_absolute()) return fs::path(x)/"JES/shaders"; const char* h=std::getenv("HOME"); if(!h) throw std::runtime_error("HOME unavailable"); return fs::path(h)/".cache/JES/shaders"; }
#ifdef JES_PRIVATE_ASSETS
fs::path private_assets() {
    std::error_code ec;
    auto bin = fs::read_symlink("/proc/self/exe", ec);
    return ec ? fs::path{} : bin.parent_path() / JES_PRIVATE_ASSETS;
}
#endif
std::string compiler() { if(const char* p=std::getenv("JES_SHADERC")) if(*p) return p;
#ifdef JES_PRIVATE_ASSETS
 return (private_assets() / "tools/vw-shaderc").string();
#elif defined(JES_SHADERC_PATH)
 return JES_SHADERC_PATH;
#else
 return "vw-shaderc";
#endif
}
std::string glslc() {
    if (const char* path = std::getenv("VW_GLSLC"); path && *path) return path;
#ifdef JES_GLSLC_PATH
    return JES_GLSLC_PATH;
#else
    return "glslc";
#endif
}
void compile(const fs::path& src, const fs::path& out, const fs::path& dep, const fs::path& include) {
    std::vector<std::string> args{compiler(), "--glslc", glslc(), "-I", include.string(),
        "--depfile", dep.string(), src.string(), "-o", out.string()};
#ifdef JES_PRIVATE_ASSETS
    args.insert(args.begin() + 5, {"-I", (private_assets() / "shader-include").string()});
#endif
    std::vector<char*> argv;
    for (auto& arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);
    pid_t pid;
    const int error = posix_spawnp(&pid, argv.front(), nullptr, nullptr, argv.data(), environ);
    if (error) throw std::runtime_error("cannot spawn vw-shaderc: " + std::to_string(error));
    int status;
    pid_t reaped;
    do { reaped = waitpid(pid, &status, 0); } while (reaped < 0 && errno == EINTR);
    if (reaped < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        throw std::runtime_error("vw-shaderc failed with GLSL compiler " + glslc());
}
using Deps=std::map<std::string,std::string>;
// Make depfile: escaped whitespace and line continuations.
Deps dependencies(const fs::path& dep,const fs::path& generated) { auto s=read(dep); auto colon=s.find(':'); if(colon==std::string::npos) throw std::runtime_error("invalid shader depfile"); Deps d; std::string token; auto flush=[&]{if(!token.empty()){auto p=fs::absolute(token).lexically_normal(); if(p!=generated) d[p.string()]=fingerprint(p);token.clear();}}; for(size_t i=colon+1;i<s.size();++i){char c=s[i];if(c=='\\' && i+1<s.size()){char n=s[++i];if(n=='\n') {flush();continue;}token+=n;}else if(std::isspace(static_cast<unsigned char>(c))) flush();else token+=c;}flush();return d; }
std::string identity(const std::string& source, const Deps& deps) {
    static const std::string toolchain = compiler() + " " + fingerprint(compiler()) + "\n" +
        glslc() + " " + fingerprint(glslc());
    std::ostringstream result;
    result << "JES-shader-schema-v3\n" << toolchain << '\n' << source;
    for (const auto& [path, hash] : deps) result << '\n' << std::quoted(path) << ' ' << hash;
    return hash(result.str());
}
using Stamp = std::pair<fs::file_time_type, std::uintmax_t>;
using Stamps = std::map<std::string, Stamp>;
Stamp stamp(const std::string& path) {
    std::error_code error;
    const auto modified = fs::last_write_time(path, error);
    return {modified, error ? 0 : fs::file_size(path, error)};
}
Stamps stamps(const std::string& path, const Deps& deps) {
    Stamps files{{path, stamp(path)}};
    for (const auto& [name, _] : deps) files.try_emplace(name, stamp(name));
    return files;
}
bool valid(const Deps& d){for(auto& [p,h]:d)if(fingerprint(p)!=h)return false;return true;}
struct Temp {fs::path path; explicit Temp(const fs::path& root){auto s=(root/".build-XXXXXX").string();if(!mkdtemp(s.data()))throw std::runtime_error("mkdtemp failed");path=s;}~Temp(){std::error_code e;fs::remove_all(path,e);}};
struct Result {std::shared_ptr<const ShaderArtifact> artifact;Deps deps;};
Result build(const std::string& path,const std::string& source){auto schema=ShaderSchema::parse(source);auto root=cache_dir();fs::create_directories(root);auto index=root/(hash(path)+".index");Deps deps;std::string key;{std::ifstream f(index);f>>key;std::string p,h;while(f>>std::quoted(p)>>h)deps[p]=h;if(!key.empty()&&valid(deps)&&key==identity(source,deps)&&fs::is_regular_file(root/(key+".vws"))&&fs::file_size(root/(key+".vws"))>0)return {std::make_shared<ShaderArtifact>(ShaderArtifact{std::move(schema),(root/(key+".vws")).string()}),deps};}
 Temp tmp(root);auto generated=tmp.path/"shader.comp";auto binary=tmp.path/"shader.vws";auto dep=tmp.path/"shader.d";write(generated,schema.glsl);compile(generated,binary,dep,fs::path(path).parent_path());deps=dependencies(dep,generated);if(read(path)!=source||!valid(deps))throw std::runtime_error("source changed during compilation");key=identity(source,deps);if(!fs::is_regular_file(binary)||fs::file_size(binary)==0)throw std::runtime_error("empty shader output");fs::rename(generated,root/(key+".comp"));fs::rename(binary,root/(key+".vws"));std::ostringstream manifest;manifest<<key<<'\n';for(auto& [p,h]:deps)manifest<<std::quoted(p)<<' '<<h<<'\n';write(tmp.path/"index",manifest.str());fs::rename(tmp.path/"index",index);return {std::make_shared<ShaderArtifact>(ShaderArtifact{std::move(schema),(root/(key+".vws")).string()}),deps};}
}
struct ShaderManager::Impl {
    struct Entry {
        std::shared_ptr<const ShaderArtifact> good;
        Stamps seen;
        Deps deps;
    };
    std::mutex mutex;
    std::condition_variable cv;
    std::map<std::string, Entry> entries;
    std::shared_ptr<const ShaderArtifact> builtin;
    bool stop = false;
    std::thread worker;

    Impl() : worker([this] { run(); }) {}
    ~Impl() {
        { std::lock_guard lock(mutex); stop = true; }
        cv.notify_all();
        worker.join();
    }

    void run() {
        std::unique_lock lock(mutex);
        cv.wait(lock, [&] { return stop || !entries.empty(); });
        while (!stop) {
            std::vector<std::string> paths;
            for (const auto& [path, _] : entries) paths.push_back(path);
            lock.unlock();
            for (const auto& path : paths) {
                Deps deps;
                Stamps previous;
                {
                    std::lock_guard guard(mutex);
                    deps = entries.at(path).deps;
                    previous = entries.at(path).seen;
                }
                auto observed = stamps(path, deps);
                if (observed == previous) continue;
                try {
                    const auto source = read(path);
                    auto result = build(path, source);
                    observed = stamps(path, result.deps);
                    if (read(path) != source || !valid(result.deps)) continue;
                    {
                        std::lock_guard guard(mutex);
                        auto& entry = entries.at(path);
                        entry.good = std::move(result.artifact);
                        entry.deps = std::move(result.deps);
                        entry.seen = std::move(observed);
                    }
                    std::cerr << "[shader] ready: " << path << '\n';
                } catch (const std::exception& e) {
                    std::lock_guard guard(mutex);
                    entries.at(path).seen = std::move(observed);
                    std::cerr << "[shader] " << path << ": " << e.what() << '\n';
                }
            }
            lock.lock();
            if (!stop) cv.wait_for(lock, 500ms);
        }
    }
};
ShaderManager::ShaderManager():impl(std::make_unique<Impl>()){} ShaderManager::~ShaderManager()=default;
ShaderManager& ShaderManager::instance(){static ShaderManager m;return m;}
void ShaderManager::set_builtin(std::string source){try{auto schema=ShaderSchema::parse(read(source));if(!source.ends_with(".jes.comp"))throw std::runtime_error("invalid builtin suffix");auto binary=source.substr(0,source.size()-9)+".vws";if(!fs::is_regular_file(binary))throw std::runtime_error("builtin binary missing: "+binary);std::lock_guard l(impl->mutex);impl->builtin=std::make_shared<ShaderArtifact>(ShaderArtifact{std::move(schema),binary});}catch(const std::exception& e){std::cerr<<"[shader] builtin: "<<e.what()<<'\n';}}
std::shared_ptr<const ShaderArtifact> ShaderManager::get(const std::string& source, bool fallback){std::lock_guard l(impl->mutex);if(source.empty())return impl->builtin;auto [it,added]=impl->entries.try_emplace(source);if(added){std::cerr<<"[shader] requested: "<<source<<"; compiler: "<<compiler()<<"; GLSL compiler: "<<glslc()<<'\n';impl->cv.notify_one();}return it->second.good ? it->second.good : fallback ? impl->builtin : nullptr;}
}
