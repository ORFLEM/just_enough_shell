#include "bar/plugin_popup_icon.hpp"

#include <cstdlib>
#include <iostream>

using Json=nlohmann::json;
using JES::plugin_popup_icon::parse;

void check(bool pass,const char* why) {
    if (!pass) {
        std::cerr<<why<<'\n';
        std::exit(1);
    }
}

int main() {
    const auto rgba=[](Json w,Json h,std::string bytes) {
        return Json{{"width",std::move(w)},{"height",std::move(h)},{"rgba",std::move(bytes)}};
    };
    const auto one=parse(rgba(1,1,"ESIzRA=="));
    check(one && one->width==1 && one->height==1 && one->rgba->at(0)==0x44332211u,"RGBA order / alpha");
    const auto two=parse(rgba(1,2,"/wAA/wD/AIA="));
    check(two && two->width==1 && two->height==2 && two->rgba->at(0)==0xff0000ffu &&
          two->rgba->at(1)==0x8000ff00u,"second pixel / single padding");
    const auto three=parse(rgba(3,1,"AAAAAAAAAAAAAAAA"));
    check(three && three->rgba->size()==3,"unpadded when aligned");
    check(JES::plugin_popup_icon::equal(one,parse(rgba(1,1,"ESIzRA=="))) &&
          !JES::plugin_popup_icon::equal(one,parse(rgba(1,1,"ESIzRQ=="))) &&
          !JES::plugin_popup_icon::equal(one,two) &&
          !JES::plugin_popup_icon::equal(one,std::nullopt) &&
          JES::plugin_popup_icon::equal(std::nullopt,std::nullopt),"content equality, not pointer identity");
    const auto max=parse(rgba(16u,16u,std::string(1366,'A')+"=="));
    check(max && max->rgba->size()==256,"largest icon");

    for (const auto* bad:{"ESIzRA","ESIzRA=\n","ESIzRA=A","ESIzRB==","ES=zRA==","ESIz-A==","ESIz_A==",
                           "E IzRA==","AAAAAAAAAAAA","/etc/passwd","data:image/png;base64,AAAA"})
        check(!parse(rgba(1,1,bad)),bad);
    check(!parse(rgba(1,2,"/wAA/wD/AIB=")),"noncanonical base64 padding bits");
    check(!parse(rgba(1,1,std::string(64*1024,'A'))),"encoded size bound");
    for (const auto& dim: {Json(0),Json(-1),Json(17),Json(1.0),Json(true),Json("1"),Json(18446744073709551615ULL)})
        check(!parse(rgba(dim,1,"ESIzRA=="))&&!parse(rgba(1,dim,"ESIzRA==")),"invalid dimension");
    check(!parse(Json::array()) && !parse(nullptr),"reject non-object");
    check(!parse(Json{{"width",1},{"height",1},{"path","/tmp/icon"}}),"reject path");
    check(!parse(Json{{"width",1},{"height",1},{"rgba",42}}),"reject non-string");
    auto extra=rgba(1,1,"ESIzRA==");
    extra["url"]="https://example.com/image";
    check(!parse(extra),"reject extra fields");
    std::cout<<"Popup icon RGBA tests passed\n";
}
