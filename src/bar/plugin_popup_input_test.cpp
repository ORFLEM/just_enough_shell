#include "plugin_popup_input.hpp"
#include <iostream>
#include <filesystem>
#include <string>
using namespace JES::plugin_popup_input;
namespace fs=std::filesystem;
#define CHECK(expr) do { if(!(expr)) { std::cerr << "Failed: " << #expr << '\n'; return 1; } } while(false)
int main() {
    constexpr auto uuid="71708531-43cf-4ba7-9277-8fa9fd9e88eb";
    char root[]="/tmp/jes-popup-input-test.XXXXXX";
    CHECK(::mkdtemp(root));
    ::setenv("XDG_RUNTIME_DIR",root,1);
    const auto dir=fs::path(root)/directory;
    CHECK(::mkdir(dir.c_str(),0700)==0);
    const auto path=(dir/(std::string(uuid)+".sock")).string();
    CHECK(!send(uuid,"tray","test","click"));
    const Fd receiver(::socket(AF_UNIX,SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0));
    CHECK(receiver.value>=0);
    sockaddr_un address{.sun_family=AF_UNIX,.sun_path={}};
    CHECK(path.size()<sizeof address.sun_path);
    std::memcpy(address.sun_path,path.c_str(),path.size()+1);
    CHECK(::bind(receiver.value,reinterpret_cast<const sockaddr*>(&address),sizeof address)==0);
    CHECK(::chmod(path.c_str(),0600)==0);
    CHECK(!send(uuid,"../tray","test","click"));
    CHECK(!send(uuid,"tray","test","run"));
    CHECK(!send(uuid,"tray","test","scroll"));
    CHECK(send(uuid,"tray","test","right_click",111));
    char buf[500];
    auto n=::recv(receiver.value,buf,sizeof buf,0);
    CHECK(n>0);
    const auto data=nlohmann::json::parse(buf,buf+n);
    CHECK(data.at("widget")=="tray" && data.at("item")=="test" &&
           data.at("action")=="right_click" && data.at("delta")==0);
    CHECK(send(uuid,"tray","test","scroll",-900));
    n=::recv(receiver.value,buf,sizeof buf,0);
    CHECK(n>0 && nlohmann::json::parse(buf,buf+n).at("delta")==-120);
    CHECK(::chmod(path.c_str(),0666)==0 && !send(uuid,"tray","test","click"));
    fs::remove(path);
    CHECK(::symlink("/tmp",path.c_str())==0 && !send(uuid,"tray","test","click"));
    fs::remove_all(root);
}
