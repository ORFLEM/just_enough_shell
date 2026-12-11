#include "jes_shader_vars.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
int main(int argc,char** argv) { try { if(argc!=3) return 2; std::ifstream in(argv[1]); in.exceptions(std::ios::badbit); if(!in) return 2; std::ostringstream s; s<<in.rdbuf(); auto schema=JES::spectralium::ShaderSchema::parse(s.str()); std::ofstream out(argv[2]); out.exceptions(std::ios::badbit|std::ios::failbit); out<<schema.glsl; } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; } }
