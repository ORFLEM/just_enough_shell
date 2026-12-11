#include "jes_shader_vars.hpp"
#include <regex>
#include <sstream>
#include <stdexcept>
#include <unordered_set>
#include <cmath>
#include <limits>
namespace JES::spectralium {
namespace {
float number(const std::string& s) { size_t n=0; float v=std::stof(s,&n); if(n!=s.size() || !std::isfinite(v)) throw std::runtime_error("invalid float: "+s); return v; }
ShaderValue initial(const std::string& t,const std::string& d) {
    if(t=="float") return d.empty()?0.f:number(d);
    if(t=="bool") { if(d.empty()||d=="false") return false; if(d=="true") return true; throw std::runtime_error("invalid bool"); }
    if(t=="int") { size_t n=0; long long v=d.empty()?0:std::stoll(d,&n); if(n!=d.size()||v < -16777216 || v > 16777216) throw std::runtime_error("int outside exact float range"); return int32_t(v); }
    if(!d.empty()) throw std::runtime_error("vector/array defaults not supported yet");
    if(t=="vec2") return std::array<float,2>{};
    if(t=="vec3") return std::array<float,3>{};
    if(t=="vec4") return std::array<float,4>{};
    return std::vector<float>{};
}
size_t width(const std::string& t) { if(t=="float[]") return 2; if(t.starts_with("vec")) return t.back()-'0'; return 1; }
}
ShaderSchema ShaderSchema::parse(const std::string& source) {
    ShaderSchema out; std::istringstream in(source); std::string line; size_t offset=0; std::unordered_set<std::string> names;
    const std::regex decl(R"(^\s*#pragma\s+jes\s+var\s+(float\[\]|float|int|bool|vec[234])\s+([a-zA-Z_][a-zA-Z_0-9]*)(?:\s*=\s*([^\s]+))?\s*$)");
    while(std::getline(in,line)) {
        std::smatch m;
        if (!std::regex_match(line, m, decl)) {
            if (line.find("#pragma jes var") != std::string::npos)
                throw std::runtime_error("invalid JES declaration: " + line);
            out.glsl += line + '\n';
            // Keep existing shaders using vw_time() on the same clock as new
            // source files reading slot zero. Insert this after vw's declaration.
            const auto first = line.find_first_not_of(" \t");
            if (first != std::string::npos && line.compare(first, 8, "#include") == 0 &&
                line.find("vw/shader.glsl", first + 8) != std::string::npos)
                out.glsl += "#define vw_time() vw_param(0)\n";
            continue;
        }
        std::string t=m[1], n=m[2], d=m[3];
        if(!names.insert(n).second || n.starts_with("vw_") || n.starts_with("gl_")) throw std::runtime_error("invalid or duplicate name: "+n);
        out.fields.push_back({n,t,initial(t,d)});
        auto read=[](size_t i){return "vw_data("+std::to_string(i)+")";};
        if(t=="float[]") {
            out.glsl+="#define "+n+"_length() int("+read(offset+1)+")\n";
            out.glsl+="#define "+n+"(i) vw_data(int("+read(offset)+") + int(i))\n";
        } else {
            std::string expr=read(offset);
            if(t=="bool") expr="("+expr+" != 0.0)";
            else if(t=="int") expr="int("+expr+")";
            else if(t.starts_with("vec")) { expr=t+"("; for(size_t j=0;j<width(t);++j) {if(j)expr+=", ";expr+=read(offset+j);}expr+=")"; }
            out.glsl+="#define "+n+" ("+expr+")\n";
        }
        offset+=width(t);
    }
    return out;
}
std::vector<float> ShaderSchema::pack(const ShaderVars& vars) const {
    size_t header=0; for(auto& f:fields) header+=width(f.type);
    std::vector<float> result(header); size_t offset=0;
    for(auto& f:fields) {
        auto it=vars.find(f.name); const auto& v=it==vars.end()?f.fallback:it->second;
        if(v.index()!=f.fallback.index()) throw std::runtime_error("wrong type: "+f.name);
        std::visit([&](const auto& x){using T=std::decay_t<decltype(x)>;
            if constexpr(std::is_same_v<T,std::vector<float>>) { if(result.size()>16777216 || x.size()>16777216-result.size()) throw std::runtime_error("shader buffer too large"); result[offset]=float(result.size()); result[offset+1]=float(x.size()); result.insert(result.end(),x.begin(),x.end()); }
            else if constexpr(std::is_arithmetic_v<T>) { if constexpr(std::is_same_v<T,int32_t>) if(x < -16777216 || x > 16777216) throw std::runtime_error("int outside exact float range"); result[offset]=float(x); }
            else { for(size_t j=0;j<x.size();++j) result[offset+j]=x[j]; }
        },v); offset+=width(f.type);
    }
    for(auto& [name,v]:vars) { bool found=false; for(auto& f:fields) if(f.name==name) found=true; if(!found) throw std::runtime_error("unknown shader variable: "+name); }
    return result;
}
}
