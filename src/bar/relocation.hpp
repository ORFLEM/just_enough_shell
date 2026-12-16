#pragma once
#include <algorithm>
#include <chrono>
#include <string_view>

namespace JES::bar_relocation {
enum class Edge { top, bottom, left, right };
constexpr Edge edge(std::string_view name) {
    if(name=="bottom") return Edge::bottom;
    if(name=="left") return Edge::left;
    if(name=="right") return Edge::right;
    return Edge::top;
}
constexpr bool side(Edge e) { return e==Edge::left || e==Edge::right; }

class Motion {
public:
    using Clock=std::chrono::steady_clock;
    enum class Phase { idle, hide, travel };
    struct Rail { bool present; float hidden; };

    void reset(Edge e) { active_=incoming_=wanted_=e; phase_=Phase::idle; }
    Edge active() const { return active_; }
    bool running() const { return phase_!=Phase::idle; }

    void request(Edge e,float scale,float popup_seconds,Clock::time_point now) {
        if(scale<=0.f) { reset(e); return; }
        if(e==wanted_) return;
        wanted_=e;
        scale_=scale;
        if(phase_==Phase::travel) return;
        if(e==active_) { reset(e); return; }
        // Re-target while hiding, without replaying the popup closure.
        if(phase_==Phase::hide) {
            incoming_=e;
            until_=std::max(until_,after(now,prewarm));
            return;
        }
        begin_hide(now,std::max(prewarm,popup_seconds*scale));
    }

    bool advance(Clock::time_point now) {
        if(!running()) return false;
        if(now<until_) return true;
        if(phase_==Phase::hide) {
            phase_=Phase::travel;
            since_=now;
            until_=after(now,std::max(prewarm,.29f*scale_));
        } else {
            active_=incoming_;
            if(active_==wanted_) reset(active_);
            else begin_hide(now,prewarm);
        }
        return true;
    }

    Rail rail(Edge e,Clock::time_point now) const {
        if(phase_==Phase::idle) return {e==active_,0.f};
        if(phase_==Phase::hide) return {e==active_ || e==incoming_,e==incoming_?1.f:0.f};
        const float total=std::chrono::duration<float>(until_-since_).count();
        const float t=std::clamp(std::chrono::duration<float>(now-since_).count()/total,0.f,1.f);
        // Use the same time and complementary distances on both edges.
        const float slide=t*t*(3.f-2.f*t);
        if(e==active_) return {true,slide};
        if(e==incoming_) return {true,1.f-slide};
        return {false,0.f};
    }
private:
    static constexpr float prewarm=.065f;
    static Clock::time_point after(Clock::time_point at,float sec) {
        return at+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(sec));
    }
    void begin_hide(Clock::time_point now,float seconds) {
        incoming_=wanted_;
        phase_=Phase::hide;
        until_=after(now,seconds);
    }
    Edge active_=Edge::top,incoming_=Edge::top,wanted_=Edge::top;
    Phase phase_=Phase::idle;
    float scale_=1.f;
    Clock::time_point since_{},until_{};
};
} // namespace JES::bar_relocation
