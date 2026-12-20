#include "plugin_host/mvp_backend.hpp"
#include <cassert>
#include <iostream>

using namespace JES::mvp;

int main(int argc,char** argv) {
    assert(argc>=5);
    BackendPolicy policy;
    policy.bubblewrap=argv[1];
    for(int i=4;i<argc;++i) policy.runtime_roots.emplace_back(argv[i]);
    const std::filesystem::path package=argv[2];
    const int file=open(argv[3],O_RDONLY|O_CLOEXEC);
    assert(file>=0);
    setenv("JES_TEST_PRIVATE","synthetic",1);
    assert(dup2(file,70)>=0);
    auto simple=run_backend(package,"fixture",{{"op","check"}},policy);
    if(!simple.ok()) {
        std::cerr<<"sandbox status "<<static_cast<int>(simple.status)<<'\n';
        return 1;
    }
    assert(simple.response==nlohmann::json({{"selected_file",false},{"ambient_file",false},
        {"inherited",false},{"network_socket",false},{"parent_env",false}}));
    policy.read_files.push_back({"note",file});
    assert(run_backend(package,"fixture",{{"op","check"}},policy).status==BackendStatus::denied_capability);
    policy.requested={"fs.read"};
    auto selected=run_backend(package,"fixture",{{"op","check"}},policy);
    assert(selected.ok() && selected.response.value("selected_file",false));
    policy.requested.push_back("media.capture.audio");
    assert(run_backend(package,"fixture",{{"op","check"}},policy).status==BackendStatus::denied_capability);
    policy.requested.pop_back();
    assert(run_backend(package,"../fixture",{{"op","check"}},policy).status==BackendStatus::invalid_package);
    assert(run_backend(package,"link",{{"op","check"}},policy).status==BackendStatus::invalid_package);
    assert(run_backend(package,"fixture",{{"op","bad-json"}},policy).status==BackendStatus::invalid_response);
    assert(run_backend(package,"fixture",{{"op","overrun"}},policy).status==BackendStatus::invalid_response);
    assert(run_backend(package,"fixture",{{"op","crash"}},policy).status==BackendStatus::failed);
    assert(run_backend(package,"fixture",{{"op","pause"}},policy,std::chrono::milliseconds(120)).status==BackendStatus::timeout);
    policy.bubblewrap="/does-not-exist/bwrap";
    assert(run_backend(package,"fixture",{{"op","check"}},policy).status==BackendStatus::unavailable);
    close(70);
    close(file);
    std::cout<<"MVP_BACKEND_DEFAULT_DENY_GRANT_TIMEOUT_CRASH_PASS\n";
}
