#include "plugin_host/mvp_model.hpp"
#include <iostream>
#include <thread>
int main(int argc,char** argv){
    if(argc!=3)return 1;
    const auto port=std::stoul(argv[1]);
    const std::string mode=argv[2];
    auto messages=nlohmann::json::array({{{"role",mode=="invalid"?"tool":"user"},
                                     {"content","hello, local test"}}});
    std::atomic_bool canceled=mode=="already-canceled";
    std::jthread stop;
    if(mode=="cancel")stop=std::jthread([&]{
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        canceled.store(true);
    });
    std::cout<<JES::mvp::request_local_model(mode!="not-declared",mode=="not-granted"?0:port,
                                          messages,&canceled).dump()<<'\n';
}
