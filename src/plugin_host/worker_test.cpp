#include "client.hpp"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
    assert(argc==3);
    namespace P=JES::isolated_panel;
    assert(P::run(argv[2],"good.cpp","{}",argv[1]).ok);
    assert(!P::run(argv[2],"crash.cpp","{}",argv[1]).ok);
    assert(P::run(argv[2],"good.cpp","{}",argv[1]).ok);
    assert(!P::run(argv[2],"bad.cpp","{}",argv[1]).ok);
    assert(!P::run(argv[2],"large.cpp","{}",argv[1]).ok);
    std::puts("native source worker: success, crash, recovery, malformed/oversize responses passed");
}
