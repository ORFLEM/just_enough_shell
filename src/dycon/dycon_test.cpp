#include "dycon/motion.hpp"
#include "dycon/catalog.hpp"

#include <cassert>
#include <chrono>
#include <iostream>

using namespace JES::dycon;
using namespace std::chrono_literals;

static void check_visible_and_inside(Visual visual, bool margins=true) {
    constexpr unsigned size = 96;
    const auto pixels=paint(visual,size);
    unsigned ink=0;
    for(unsigned y=0;y<size;++y) for(unsigned x=0;x<size;++x) {
        const auto alpha=pixels[y*size+x]>>24;
        if(alpha>16) {
            if(margins) assert(x>=3 && y>=3 && x<size-3 && y<size-3);
            ++ink;
        }
    }
    assert(ink>100);
}

int main() {
    assert(clock_dial("00:00:00").hour==0 && clock_dial("00:00:00").minute==0);
    assert(clock_dial("23:55:59").hour==11 && clock_dial("23:55:59").minute==11);
    assert(clock_dial("18:04:59").minute==0 && clock_dial("18:05:00").minute==1);
    assert(clock_dial("24:00").hour<0 && clock_dial("10:60").minute<0);
    assert(clock_nearest(11,0)==12 && clock_nearest(0,11)==-1 && clock_nearest(23,0)==24);
    unsigned dial_checks=0;
    for(int h=0;h<12;h++) for(int m=0;m<12;m++) {
        const auto a=compose({.from=Glyph::clock,.to=Glyph::clock,.dial={float(h),float(m)}});
        const auto b=compose({.from=Glyph::clock,.to=Glyph::calendar,.mix=1.f,.dial={float(h),float(m)}});
        assert(a.size()==2 && b.size()==2);
        const auto& hand=a[1].paths.front();
        assert(hand.size()==3 && hand[1].x==12.f && hand[1].y==12.f);
        for(auto point:hand)assert(point.x>5.f&&point.y>5.f&&point.x<19.f&&point.y<19.f);
        ++dial_checks;
    }
    assert(dial_checks==144);
    // Test every quantized intermediate angle and every visible hand frame
    // during the clock-to-calendar transition, not just cardinal positions.
    for(int tick=0;tick<96;++tick) for(int frame=0;frame<=10;++frame) {
        const auto pose=clock_pose(float(frame)/24.f,{0.f,float(tick)/8.f});
        const auto& ring=pose[0].paths[0];
        const auto& hands=pose[1].paths[0];
        float gap=100.f;
        for(std::size_t edge=1;edge<ring.size();++edge)
            for(std::size_t k=1;k<hands.size();++k) for(unsigned sample=0;sample<=8;++sample) {
                const auto p=hands[k-1]+(hands[k]-hands[k-1])*(float(sample)/8.f);
                gap=std::min(gap,distance(p,ring[edge-1],ring[edge])-2.f);
            }
        assert(gap>(frame==0?2.0f:1.35f)); // stroke edges, in the 24-unit viewbox
    }
    for(unsigned size:{13u,16u,18u,24u}) {
        constexpr std::array variants{Glyph::volume_mute,Glyph::volume_quiet,
            Glyph::volume_low,Glyph::volume_medium,Glyph::volume_high};
        for(auto one:variants) for(auto two:variants) {
            const auto from=volume_pose(one), to=volume_pose(two);
            const auto expected=paint({.from=one,.to=one},size);
            const auto end=paint({.from=two,.to=two},size);
            for(unsigned k=0;k<=24;k++) {
                VolumePose pose;
                for(unsigned n=0;n<4;n++) pose[n]=std::lerp(from[n],to[n],float(k)/24.f);
                const auto pixels=paint({.from=one,.to=one,.volume=pose},size);
                for(unsigned y=0;y<size;y++) for(unsigned x=0;x<size*11/24;x++)
                    assert(pixels[y*size+x]==expected[y*size+x]); // cone never shakes or fades
                if(k==0||one==two) assert(pixels==expected);
                if(k==24) assert(pixels==end);
            }
        }
    }
    assert(volume_glyph("muted")==Glyph::volume_mute && volume_glyph(-1)==Glyph::volume_mute);
    assert(volume_glyph("0")==Glyph::volume_quiet && volume_glyph(25)==Glyph::volume_quiet);
    assert(volume_glyph(26)==Glyph::volume_low && volume_glyph("50")==Glyph::volume_low);
    assert(volume_glyph(51)==Glyph::volume_medium && volume_glyph("75")==Glyph::volume_medium);
    assert(volume_glyph("76")==Glyph::volume_high && volume_glyph(100)==Glyph::volume_high);
    assert(volume_glyph(130)==Glyph::volume_high);
    assert(volume_glyph("")==Glyph::volume_mute && volume_glyph("42x")==Glyph::volume_mute);
    for(const unsigned size:{13,18,96}) {
        const auto mute=paint({.from=Glyph::volume_mute,.to=Glyph::volume_mute},size);
        const auto low=paint({.from=Glyph::volume_low,.to=Glyph::volume_low},size);
        const auto mid=paint({.from=Glyph::volume_medium,.to=Glyph::volume_medium},size);
        const auto high=paint({.from=Glyph::volume_high,.to=Glyph::volume_high},size);
        const auto quiet=paint({.from=Glyph::volume_quiet,.to=Glyph::volume_quiet},size);
        assert(mute!=quiet && quiet!=low && low!=mid && mid!=high);
        for(unsigned y=0;y<size;y++) for(unsigned x=(size*12+23)/24;x<size;x++)
            assert((quiet[y*size+x]>>24)==0);
    }
    assert(weather_glyph("01d")==Glyph::sun && weather_glyph("01n")==Glyph::moon);
    assert(weather_glyph("02d")==Glyph::partly && weather_glyph("04n")==Glyph::cloud);
    assert(weather_glyph("09n")==Glyph::rain && weather_glyph("10d")==Glyph::rain);
    assert(weather_glyph("11d")==Glyph::storm && weather_glyph("13d")==Glyph::snow);
    assert(weather_glyph("50n")==Glyph::fog && weather_glyph({},"")==Glyph::fog);
    assert(weather_glyph({},"󰖐")==Glyph::cloud && weather_glyph("bad")==Glyph::unknown);
    for(int i=0;i<static_cast<int>(Glyph::count);++i) {
        const auto g=static_cast<Glyph>(i);
        check_visible_and_inside({g,g,1.f,0.f});
    }
    for(const auto& item:catalog) {
        assert(catalog_find(item.name)==&item && catalog_glyph(item.name)==item.glyph);
        assert(!item.category.empty());
        const auto* partner=catalog_find(item.partner);
        if(!item.partner.empty())assert(partner && catalog_transition_seconds(item.glyph,partner->glyph)>0.f);
        for(const auto size:{16u,18u,24u}) {
            const auto bitmap=paint({item.glyph,item.glyph},size);
            assert(std::count_if(bitmap.begin(),bitmap.end(),[](auto p){return p>>24;})>8);
            if(item.glyph!=Glyph::app_fallback)assert(bitmap!=paint({Glyph::app_fallback,Glyph::app_fallback},size));
        }
    }
    for(const auto& headings:{arrow_headings,chevron_headings}) {
        for(int a=0;a<4;++a)for(int b=a+1;b<4;++b) {
            const auto one=headings[a], two=headings[b];
            assert(catalog_transition_seconds(one,two)>0.f);
            assert(catalog_transition_seconds(one,two)==catalog_transition_seconds(two,one));
            constexpr unsigned size=18;
            const auto first=paint({one,one},size), last=paint({two,two},size);
            assert(first!=last && first==paint({one,two,0},size) && last==paint({one,two,1},size));
            assert(paint({one,two,.5f},size)!=first && paint({one,two,.5f},size)!=last);
            const auto rest=compose({.from=one,.to=one}).front().paths;
            for(int frame=1;frame<16;++frame) {
                const float t=frame/16.f;
                const auto mid=compose({.from=one,.to=two,.mix=t});
                assert(mid.size()==1 && mid.front().opacity==1.f);
                assert(paint({one,two,t},size)==paint({two,one,1.f-t},size));
                check_visible_and_inside({one,two,t});
                const auto& ink=mid.front().paths;
                assert(rest.size()==ink.size());
                for(std::size_t n=0;n<rest.size();++n) {
                    assert(rest[n].size()==ink[n].size());
                    for(std::size_t k=0;k<rest[n].size();++k) {
                        const auto p=rest[n][k]-Point{12,12}, q=ink[n][k]-Point{12,12};
                        assert(std::abs(dot(p,p)-dot(q,q))<.001f);
                    }
                }
                // Compare the tip rotation with the expected shortest
                // angular distance. Opposite headings must traverse pi.
                const auto p=rest.front()[1]-Point{12,12}, q=ink.front()[1]-Point{12,12};
                const auto tip=std::atan2(p.x*q.y-p.y*q.x,dot(p,q));
                const auto expected=std::min(b-a,4-b+a)*pi*.5f*t;
                assert(std::abs(std::abs(tip)-expected)<.001f);
            }
        }
    }
    {
        for(const auto a:arrow_headings)for(const auto b:chevron_headings)
            assert(catalog_transition_seconds(a,b)==0.f);
        const auto glyph=Glyph::external_link;
        assert(catalog_self_preview(glyph) && !catalog_self_preview(Glyph::link));
        const auto rest=compose({.from=glyph,.to=glyph});
        assert(rest.size()==2);
        for(int frame=0;frame<=16;++frame) {
            const auto t=frame/16.f;
            const auto visual=Visual{.from=glyph,.to=glyph,.link_motion=t};
            const auto moving=compose(visual);
            check_visible_and_inside(visual);
            assert(moving.size()==2 && moving[0].paths.size()==1 && moving[1].paths.size()==2);
            for(std::size_t i=0;i<rest[0].paths[0].size();++i) {
                const auto delta=moving[0].paths[0][i]-rest[0].paths[0][i];
                assert(delta.x==0.f && delta.y==0.f);
            }
            for(std::size_t p=0;p<rest[1].paths.size();++p)
                for(std::size_t i=0;i<rest[1].paths[p].size();++i) {
                    const auto delta=moving[1].paths[p][i]-rest[1].paths[p][i];
                    assert(std::abs(delta.x-1.35f*t)<.001f && std::abs(delta.y+1.35f*t)<.001f);
                }
        }
        assert(paint({.from=glyph,.to=glyph,.link_motion=1},18)!=paint({glyph,glyph},18));
    }
    assert(catalog_glyph("not-a-public-icon")==Glyph::app_fallback);
    for(const auto a:{Glyph::microphone,Glyph::send,Glyph::chevron_up,Glyph::bell,Glyph::volume_low}) {
        const auto b=a==Glyph::microphone?Glyph::microphone_muted:a==Glyph::send?Glyph::stop:
            a==Glyph::chevron_up?Glyph::chevron_down:a==Glyph::bell?Glyph::bell_off:Glyph::volume_high;
        const unsigned size=18;
        const auto first=paint({a,a},size), last=paint({b,b},size);
        assert(first!=last && first==paint({a,b,0},size) && last==paint({a,b,1},size));
        const auto middle=paint({a,b,.5f},size);
        assert(middle!=first && middle!=last);
        for(int frame=1;frame<16;++frame) {
            const float t=frame/16.f;
            assert(paint({a,b,t},size)==paint({b,a,1.f-t},size));
            check_visible_and_inside({a,b,t});
        }
    }
    const auto sun=paint({Glyph::sun,Glyph::sun,1,0},96);
    const auto partly=paint({Glyph::partly,Glyph::partly,1,0},96);
    const auto middle=paint({Glyph::sun,Glyph::partly,.5f,0},96);
    assert(sun!=middle && partly!=middle);
    for(int i=0;i<=12;++i) {
        check_visible_and_inside({Glyph::sun,Glyph::partly,i/12.f,0.f},false);
        check_visible_and_inside({Glyph::cloud,Glyph::sun,i/12.f,0.f},false);
    }
    assert(paint({Glyph::rain,Glyph::rain,1,0},96)!=paint({Glyph::rain,Glyph::rain,1,.8f},96));

    for (unsigned size:{25u,30u}) {
        auto pose=Visual{.from=Glyph::snow,.to=Glyph::snow,.snow_phase=0.f};
        const auto still=paint(pose,size);
        assert(still==paint({Glyph::snow,Glyph::snow},size));
        pose.rain_strength=1.f;
        const auto first=paint(pose,size);
        unsigned moving_frames=0;
        for (int i=1;i<=60;++i) {
            pose.snow_phase=i/60.f;
            const auto frame=paint(pose,size);
            // No changes in the cloud region; flakes remain inside the icon.
            const auto cloud_end=size*14/24*size;
            assert(std::equal(first.begin(),first.begin()+cloud_end,frame.begin()));
            assert(compose(pose).size()==6);
            moving_frames+=frame!=first;
        }
        assert(moving_frames>=55);
        assert(paint(pose,size)==first); // seamless wrap
    }
    auto steadyRain=paint({Glyph::rain,Glyph::rain,1,0,0,0},96);
    assert(steadyRain==paint({Glyph::rain,Glyph::rain,1,0,.81f,0},96));
    auto fallingRain=paint({Glyph::rain,Glyph::rain,1,0,.15f,1},96);
    auto lowerRain=paint({Glyph::rain,Glyph::rain,1,0,.3f,1},96);
    assert(steadyRain!=fallingRain && fallingRain!=lowerRain);

    for (auto g:{Glyph::menu_shutdown,Glyph::menu_restart,Glyph::menu_logout,Glyph::menu_sleep,Glyph::menu_lock}) {
        const auto rest=paint({.from=g,.to=g},224);
        const auto end=paint({.from=g,.to=g,.menu_motion=1},224);
        const auto mid=paint({.from=g,.to=g,.menu_motion=.5f},224);
        assert(rest!=mid && mid!=end && rest!=end);
        check_visible_and_inside({.from=g,.to=g,.menu_motion=.5f});
    }
    for(int pose=0;pose<=32;++pose) {
        const auto t=pose/32.f;
        const auto crescent=power_menu_scene(Glyph::menu_sleep,t);
        assert(crescent.size()==1 && crescent[0].paths.size()==1);
        const auto& path=crescent[0].paths[0];
        assert(std::hypot(path.front().x-path.back().x,path.front().y-path.back().y)<.001f);
        check_visible_and_inside({.from=Glyph::menu_sleep,.to=Glyph::menu_sleep,.menu_motion=t});
    }
    assert(paint({Glyph::moon,Glyph::moon},96)!=paint({Glyph::menu_sleep,Glyph::menu_sleep},96));
    // At every sampled frame, rain/snow share the exact same opaque
    // cloud pixels above the precipitation area (both directions).
    constexpr unsigned weatherSize=96;
    const auto rainStill=paint({Glyph::rain,Glyph::rain},weatherSize);
    const auto snowStill=paint({Glyph::snow,Glyph::snow},weatherSize);
    for(const auto a:{Glyph::rain,Glyph::snow}) for(const auto b:{Glyph::rain,Glyph::snow}) if(a!=b) {
        for(int i=1;i<=19;++i){
            const auto v=paint({a,b,i/20.f},weatherSize);
            constexpr auto cloudEnd=56*weatherSize;
            assert(std::equal(v.begin(),v.begin()+cloudEnd,rainStill.begin()));
            assert(v!=rainStill && v!=snowStill);
        }
    }
    for(const auto a:{Glyph::partly,Glyph::cloud,Glyph::rain,Glyph::snow,Glyph::storm,Glyph::fog})
        for(const auto b:{Glyph::partly,Glyph::cloud,Glyph::rain,Glyph::snow,Glyph::storm,Glyph::fog}) if(a!=b) {
            for(int i=1;i<12;++i) {
                const auto t=i/12.f;
                const auto mid=compose({a,b,t}), reverse=compose({b,a,1.f-t});
                const auto cloudA=std::find_if(mid.begin(),mid.end(),[](const auto& k){return k.opacity==1.f;});
                const auto cloudB=std::find_if(reverse.begin(),reverse.end(),[](const auto& k){return k.opacity==1.f;});
                assert(cloudA!=mid.end() && cloudB!=reverse.end());
                assert(cloudA->paths[0].size()==cloudB->paths[0].size());
                for(std::size_t j=0;j<cloudA->paths[0].size();++j) {
                    const auto p=cloudA->paths[0][j], q=cloudB->paths[0][j];
                    assert(std::abs(p.x-q.x)<.001f && std::abs(p.y-q.y)<.001f);
                }
            }
        }

    for(const auto a: {Glyph::map_expand,Glyph::add}) {
        const auto b=a==Glyph::add?Glyph::check:Glyph::map_shrink;
        const auto first=paint({a,b,0},96), middle=paint({a,b,.5f},96), last=paint({a,b,1},96);
        assert(first==paint({a,a},96) && last==paint({b,b},96));
        assert(middle!=first && middle!=last && middle==paint({b,a,.5f},96));
        for(int i=1;i<12;++i)check_visible_and_inside({a,b,i/12.f});
    }

    const auto play=Glyph::transport_play, pause=Glyph::transport_pause;
    for(const auto size:{16u,18u,24u,96u}) {
        const auto first=paint({play,play},size), last=paint({pause,pause},size);
        assert(paint({play,pause,0.f},size)==first && paint({play,pause,1.f},size)==last);
        std::vector<std::vector<std::uint32_t>> distinct;
        for(int i=1;i<16;++i) {
            const float t=float(i)/16.f;
            const auto f=paint({play,pause,t},size);
            assert(f==paint({pause,play,1.f-t},size));
            if(f!=first && f!=last && std::find(distinct.begin(),distinct.end(),f)==distinct.end())
                distinct.push_back(f);
        }
        assert(distinct.size()>=4);
    }

    for(int i=1;i<16;++i){
        const auto t=float(i)/16.f;
        const auto mid=compose({Glyph::clock,Glyph::calendar,t});
        assert(mid.front().opacity==1.f && mid.front().paths.front().size()==65);
        assert(paint({Glyph::clock,Glyph::calendar,t},96)==paint({Glyph::calendar,Glyph::clock,1.f-t},96));
        check_visible_and_inside({Glyph::clock,Glyph::calendar,t});
    }

    const auto restPower=power_morph(0);
    const auto classicPower=power_morph(1);
    const auto midPower=power_morph(.5f);
    assert(restPower[0].paths[1][1].y==5.25f && classicPower[0].paths[0][1].y==10.f);
    assert(midPower[0].paths[1][1].y==7.625f);
    for(int i=1;i<=16;++i)
        check_visible_and_inside({.from=Glyph::power,.to=Glyph::power,.power_hover=i/16.f});
    for(int i=0;i<=16;++i) {
        const auto hover=i/16.f;
        const auto normal=power_morph(hover);
        const auto charging=power_morph(hover,1.f);
        const auto rim=i==16?1:0;
        assert(normal.front().paths[rim].size()==charging.front().paths[rim].size());
        for(std::size_t n=0;n<normal.front().paths[rim].size();++n) {
            assert(normal.front().paths[rim][n].x==charging.front().paths[rim][n].x);
            assert(normal.front().paths[rim][n].y==charging.front().paths[rim][n].y);
        }
        assert(charging.front().paths[1-rim].size()==4);
        for(float amount:{.25f,.5f,.75f,1.f})
            check_visible_and_inside({.from=Glyph::power,.to=Glyph::power,.power_hover=hover,.power_charging=amount});
    }
    check_visible_and_inside({.from=Glyph::lightning,.to=Glyph::lightning});
    Visual gear{.from=Glyph::settings_gear,.to=Glyph::settings_gear};
    const auto resting_gear=paint(gear,96);
    for(int i=1;i<64;++i) {
        gear.turn=i/64.f;
        check_visible_and_inside(gear);
    }
    gear.turn=.25f;
    assert(paint(gear,96)!=resting_gear);
    gear.turn=1.f;
    assert(paint(gear,96)==resting_gear);
    WeatherTransition motion;
    const auto t=WeatherTransition::Clock::time_point{}+1s;
    assert(motion.sample(Glyph::sun,true,t).mix==1.f);
    auto active=motion.sample(Glyph::cloud,true,t+50ms);
    assert(active.from==Glyph::sun && active.to==Glyph::cloud);
    active=motion.sample(Glyph::cloud,true,t+220ms);
    assert(active.mix>0.f && active.mix<1.f);
    assert(motion.sample(Glyph::cloud,true,t+450ms).mix==1.f);
    const auto snapped=motion.sample(Glyph::snow,false,t+500ms);
    assert(snapped.from==Glyph::snow && snapped.mix==1.f);
    for(const unsigned size:{16u,25u,30u,96u,144u}) {
        auto first=snapped, second=snapped, disabled=snapped;
        assert(weather_loop(first,true,1.1));
        assert(weather_loop(second,true,1.42));
        assert(!weather_loop(disabled,false,1.42));
        assert(first.snow_phase>=0.f && paint(first,size)!=paint(second,size));
        assert(paint(disabled,size)==paint(snapped,size));
    }
    auto clear=Visual{.from=Glyph::snow,.to=Glyph::cloud,.mix=1.f};
    assert(!weather_loop(clear,true,1.42));
    std::cout << "Dycon: mapping, outlines, safe bounds, physical transition, rest, reduced motion PASS\n";
}
