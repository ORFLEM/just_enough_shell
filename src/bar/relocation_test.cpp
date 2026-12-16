#include "bar/relocation.hpp"
#include <cassert>
#include <cmath>

using namespace JES::bar_relocation;
using namespace std::chrono_literals;
int main() {
    Motion m;
    const auto t=Motion::Clock::time_point{};
    m.reset(edge("top"));
    m.request(edge("right"),1.f,.32f,t);
    assert(m.running() && m.rail(Edge::top,t).hidden==0.f && m.rail(Edge::right,t).hidden==1.f);
    m.advance(t+300ms);
    assert(m.active()==Edge::top && m.rail(Edge::right,t+300ms).hidden==1.f);
    m.advance(t+330ms);
    for(int ms=350;ms<610;ms+=10) {
        const auto now=t+std::chrono::milliseconds(ms);
        m.advance(now);
        const auto a=m.rail(Edge::top,now), b=m.rail(Edge::right,now);
        assert(a.present && b.present && a.hidden>0.f && b.hidden>0.f);
        assert(std::abs(a.hidden+b.hidden-1.f)<.00001f);
        assert(m.active()==Edge::top && !m.rail(Edge::left,now).present);
    }
    m.request(Edge::bottom,1.f,.32f,t+611ms);
    m.request(Edge::left,1.f,.32f,t+612ms);
    m.advance(t+630ms);
    assert(m.running() && m.active()==Edge::right && m.rail(Edge::left,t+630ms).present);
    assert(!m.rail(Edge::bottom,t+630ms).present);
    m.advance(t+700ms);
    m.advance(t+1000ms);
    assert(!m.running() && m.active()==Edge::left);
    m.request(Edge::bottom,1.f,.32f,t+1100ms);
    m.request(Edge::left,1.f,.32f,t+1120ms);
    assert(!m.running() && m.active()==Edge::left);
    m.request(Edge::bottom,0.f,.32f,t+1200ms);
    assert(!m.running() && m.active()==Edge::bottom);
}
