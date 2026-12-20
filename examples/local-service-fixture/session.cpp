#include "jes_lib/mvp_session.hpp"
#include <iostream>

using namespace JES::mvp;
using namespace std::chrono_literals;

static void check(bool passed,std::string_view message) {
    if(!passed)throw std::runtime_error(std::string(message));
}

static void await(Session& s,const auto& condition) {
    const auto deadline=std::chrono::steady_clock::now()+5s;
    while(!condition()&&std::chrono::steady_clock::now()<deadline) {
        s.tick();
        if(!s.failure.empty())throw std::runtime_error(s.failure);
        std::this_thread::sleep_for(8ms);
    }
    check(condition(),"timeout waiting for session");
}

static void click(Session& s,unsigned which,bool gesture=true) {
    const auto& id=s.nodes.at(0).at("children").at(which).at("events").at("on_click");
    s.queue(Json{{"id",id},{"args",Json::array()},{"gesture",gesture}},s.generation);
}

int main(int argc,char** argv) try {
    if(argc!=4)return 2;
    const auto port=std::stoul(argv[1]);
    const std::string mode=argv[3];
    const Json manifest{{"local_services",Json::array({"demo"})}};
    const auto owner=[&](std::string address,std::string method,std::string path) {
        return Json{{"mvp_services",{{"demo",{{"address",address},{"method",method},{"port",port},{"path",path}}}}}};
    };
    check(service_grants({},manifest,owner("127.0.0.1","POST","/events")).empty(),"manifest capability missing");
    for(const auto path:{"/x/../y","//x","/a%2fb","/a?b","/a\\b","/a;","/a\""})
        check(service_grants({"service.local"},manifest,owner("127.0.0.1","POST",path)).empty(),"invalid path");
    check(service_grants({"service.local"},manifest,owner("localhost","POST","/events")).empty(),"no DNS names");
    check(service_grants({"service.local"},manifest,owner("127.0.0.1","GET","/events")).empty(),"no unapproved methods");
    Session s;
    s.package=argv[2];
    s.entry="worker";
    s.view="Panel";
    std::ifstream source(s.package/"entry.facet");
    s.source.assign(std::istreambuf_iterator<char>(source),{});
    if(mode!="denied") s.services=service_grants({"service.local"},manifest,owner("127.0.0.1","POST","/events"));
    s.resize({320,160,6,3,14});
    await(s,[&]{return s.generation>=1;});
    click(s,1,mode!="no-gesture");
    await(s,[&]{return s.generation>=2;});
    if(mode=="denied"||mode=="no-gesture") {
        check(s.feed->snapshot().data["status"]=="idle","unauthorized request launched");
        return 0;
    }
    if(mode=="malformed"||mode=="redirect"||mode=="wrong-type"||mode=="truncated") {
        await(s,[&]{return s.visible_service.data["status"]=="error";});
        check(s.visible_service.data["events"].empty(),"invalid response frame was published");
        return 0;
    }
    await(s,[&]{return s.visible_service.data["status"]=="running"&&s.visible_service.data["events"].size()==1;});
    check(s.nodes.at(0).at("children").at(0).at("props").at("text")=="running: 1","partial chunk not rendered");
    if(mode=="cancel"||mode=="hide") {
        if(mode=="hide")s.stop();
        else click(s,2);
        await(s,[&]{return s.visible_service.data["status"]=="canceled";});
        const auto limit=std::chrono::steady_clock::now()+900ms;
        while(ServiceFeed::inflight.load()!=0&&std::chrono::steady_clock::now()<limit)
            std::this_thread::sleep_for(8ms);
        check(ServiceFeed::inflight.load()==0,"transfer did not stop");
        check(s.visible_service.data["events"].size()==1,"unexpected data after cancel");
    } else {
        await(s,[&]{return s.visible_service.data["status"]=="done";});
        check(s.nodes.at(0).at("children").at(0).at("props").at("text")=="done: 2","final chunk not rendered");
    }
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
