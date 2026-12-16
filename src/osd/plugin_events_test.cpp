#include "osd/plugin_events.hpp"

#include <cassert>
#include <fstream>
#include <iostream>
#include <poll.h>

int main() {
    using namespace JES::plugin_events;
    using namespace std::chrono_literals;
    namespace fs=std::filesystem;
    const auto sample=[](std::string id) {
        return Json{{"osd_event",{{"id",id},{"title","Status"},{"body","Fixture"}}}};
    };
    const auto compact=[](Json event){return parse(Json{{"osd_event",std::move(event)}});};
    assert(compact({{"id","new"},{"text","Done"}})->text=="Done");
    assert(compact({{"id","level"},{"value",0}})->level==0);
    assert(compact({{"id","level"},{"value",100}})->level==100);
    assert(!compact({{"id","level"},{"value",UINT64_MAX}}));
    assert(!compact({{"id","level"},{"value",-1}}));
    assert(!compact({{"id","level"},{"value",101}}));
    assert(!compact({{"id","level"},{"value",true}}));
    assert(!compact({{"id","level"},{"value",70.0}}));
    assert(!compact({{"id","level"},{"value",70},{"icon","speaker"}}));
    assert(!compact({{"id","text"},{"text","carriage\nreturn"}}));
    fs::path home=fs::temp_directory_path()/"jes-osd-test.XXXXXX";
    auto home_string=home.string();
    if (!::mkdtemp(home_string.data())) return 1;
    home=home_string;
    struct Cleanup {fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{home};
    ::setenv("XDG_STATE_HOME",home.c_str(),1);
    JES::plugin_bar::Monitor watch;
    const int fd=watch.start();
    assert(fd>=0);
    const std::string uuid="12345678-1234-1234-1234-123456789abc";
    const auto dir=JES::plugin_bar::directory();
    const auto path=dir/(uuid+".json");
    const auto write=[&](auto data) {
        {std::ofstream tmp(dir/"publish.tmp");tmp<<data;}
        fs::rename(dir/"publish.tmp",path);
        pollfd event{fd,POLLIN,0};
        assert(::poll(&event,1,1000)==1);
        assert(watch.drain());
    };
    const auto read=JES::plugin_bar::read_payload;
    Inbox inbox;
    unsigned shown=0;
    const auto show=[&](auto owner,const auto& e) {
        assert(owner==uuid && e.title=="Status" && e.body=="Fixture");
        ++shown;
    };
    const auto t=Clock::now();
    write(sample("before_start").dump());
    inbox.sync({uuid},read);
    assert(!inbox.refresh(t,false,read,show));
    write(sample("case_open-1").dump());
    assert(inbox.refresh(t,false,read,show));
    assert(!inbox.refresh(t+4s,false,read,show));
    write(sample("case_open-2").dump());
    assert(!inbox.refresh(t+1s,false,read,show)); // cooldown
    assert(!inbox.refresh(t+4s,false,read,show)); // dropped, not queued
    write(sample("case_open-3").dump());
    assert(!inbox.refresh(t+4s,true,read,show)); // DND
    assert(!inbox.refresh(t+5s,false,read,show)); // no replay at unmute
    auto combined=sample("case_open-4");
    combined["widgets"]={{"battery",{{"text","42%"}}}};
    write(combined.dump());
    assert(JES::plugin_bar::read(uuid)["widgets"].contains("battery"));
    assert(inbox.refresh(t+6s,false,read,show));
    assert(shown==2);
    inbox.sync({},read);
    assert(!inbox.owns(uuid));
    write(sample("while_disabled").dump());
    assert(!inbox.refresh(t+10s,false,read,show));
    inbox.sync({uuid},read);
    assert(!inbox.refresh(t+11s,false,read,show));
    auto unsafe=sample("malformed");
    unsafe["osd_event"]["body"]="line\nnext";
    write(unsafe.dump());
    assert(!inbox.refresh(t+12s,false,read,show));
    unsafe=sample("extra");
    unsafe["osd_event"]["action"]="command";
    assert(!parse(unsafe));
    unsafe=sample("oversize");
    unsafe["osd_event"]["body"]=std::string(241,'a');
    assert(!parse(unsafe));
    write("{\"nest\":"+std::string(30,'[')+"0"+std::string(30,']')+"}");
    assert(read(uuid).empty());
    fs::remove(path);
    fs::create_symlink(home/"not-a-feed",path);
    assert(read(uuid).empty());
    std::cout<<"Event OSD snapshot/lifecycle checks passed\n";
}
