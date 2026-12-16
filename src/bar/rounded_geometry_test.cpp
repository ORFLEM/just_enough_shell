#include "jes_lib/rounded_geometry.hpp"
#include <cassert>
#include <cmath>
using namespace JES::rounded_geometry;
int main() {
    assert(content_guard(7,24,18)==2 && content_guard(12,24,18)==5);
    assert(content_guard(12,24,24)==12 && content_guard(12,60,18)==0);
    const auto top=end_plate(12,44,6,888,3,6);
    const auto middle=end_plate(250,44,6,888,3,6);
    const auto bottom=end_plate(844,44,6,888,3,6);
    assert(top.start==9 && top.extent==47);
    assert(middle.start==250 && middle.extent==44);
    assert(bottom.start==844 && bottom.extent==47);
    assert(screen_cut(15,30,6,false,false)==0);
    assert(std::abs(screen_cut(25,30,6,false,false)-(31-std::sqrt(336.f)))<.001f);
    assert(screen_cut(25,30,6,true,false)==0 && screen_cut(25,30,6,false,true)==0);
    for(float width:{1.f,4.f,20.f,24.f,130.f}) {
        const auto outer=fit_radius(100,width,24);
        assert(outer==.5f*std::min(width,24.f));
        assert(inner_radius(outer,2.f,width-4.f,20)==.5f*std::max(0.f,std::min(width-4.f,20.f)));
    }
    for(float radius:{4.f,10.f,15.f,25.f,50.f}) for(float margin:{0.f,1.f,3.f,8.f,25.f,80.f}) {
        const auto inset=end_inset(radius,margin);
        assert(inset>=margin && (inset>=radius || margin>=radius ||
            std::hypot(radius-inset,radius-margin)<=radius+.001f));
    }
}
