// Shared 24-unit centerline shapes for the public UI catalog.
inline Scene microphone_pose(float t) {
    auto stirrup=arc({12,10},7,0,pi);
    stirrup.insert(stirrup.begin(),{19,8});
    stirrup.push_back({5,8});
    Layer mic{{rounded_frame(9,3,15,14,3),std::move(stirrup),{{12,17},{12,22}}}};
    if(t==0.f)return {std::move(mic)};
    const Point a{4,4}, b=a+Point{16,16}*t;
    mic.mask={a,b,a};
    mic.mask_radius=2.7f;
    mic.mask_opacity=std::min(t*3.f,1.f);
    return {std::move(mic),{{{a,b}},{},std::min(t*4.f,1.f)}};
}

inline Scene send_pose(float t) {
    constexpr std::array<Point,4> plane{{{3,10},{21,3},{14,21},{10,14}}};
    constexpr std::array<Point,4> stop{{{5,5},{19,5},{19,19},{5,19}}};
    Path frame;
    for(std::size_t n=0;n<plane.size();++n) frame.push_back(plane[n]+(stop[n]-plane[n])*t);
    frame.push_back(frame.front());
    const auto tip=frame[1], fold=frame[3];
    return {{{std::move(frame)}},{{{tip,tip+(fold-tip)*(1.f-t)}},{},1.f-t}};
}

// Heading order is clockwise in the screen's Y-down coordinate space.
// Both static poses and transitions use the same path templates.
inline constexpr std::array arrow_headings{Glyph::arrow_right,Glyph::arrow_down,Glyph::arrow_left,Glyph::arrow_up};
inline constexpr std::array chevron_headings{Glyph::chevron_right,Glyph::chevron_down,Glyph::chevron_left,Glyph::chevron_up};

inline Scene directional_pose(bool chevron,float quarter_turns) {
    auto paths=chevron?std::vector<Path>{{{9.5f,6},{15.5f,12},{9.5f,18}}}:
        std::vector<Path>{{{4,12},{20,12}},{{13,5},{20,12},{13,19}}};
    const float angle=quarter_turns*pi*.5f;
    const auto c=std::cos(angle), s=std::sin(angle);
    const int axis=static_cast<int>(quarter_turns);
    for(auto& path:paths) for(auto& point:path) {
        const auto [x,y]=point-Point{12,12};
        if(quarter_turns==float(axis)) {
            // Use exact cardinal geometry, including for the endpoints of
            // an animated transition and for negative quarter turns.
            switch((axis%4+4)%4) {
            case 0: point={12+x,12+y}; break;
            case 1: point={12-y,12+x}; break;
            case 2: point={12-x,12-y}; break;
            default: point={12+y,12-x}; break;
            }
        } else point={12+c*x-s*y,12+s*x+c*y};
    }
    return {{{std::move(paths)}}};
}

inline Scene directional_morph(Glyph from,Glyph to,float mix) {
    for(bool chevron:{false,true}) {
        const auto& headings=chevron?chevron_headings:arrow_headings;
        const int a=std::find(headings.begin(),headings.end(),from)-headings.begin(),
                  b=std::find(headings.begin(),headings.end(),to)-headings.begin();
        if(a==4 || b==4)continue;
        // Canonicalize the direction before picking the arc. An opposite
        // heading uses the same semicircle on the return journey.
        const int start=std::min(a,b), end=std::max(a,b);
        const int delta=end-start<=2?end-start:end-start-4;
        return directional_pose(chevron,start+delta*(a<=b?mix:1.f-mix));
    }
    return {};
}

inline Scene external_link_pose(float motion) {
    const auto d=std::clamp(motion,0.f,1.f)*1.35f;
    const Point shift{d,-d};
    return {{{{{12,5},{5,5},{5,19},{19,19},{19,12}}}},
            {{{Point{14,4}+shift,Point{20,4}+shift,Point{20,10}+shift},
              {Point{10,14}+shift,Point{20,4}+shift}}}};
}

inline Scene bell_pose(float t) {
    Path bell{{4,17}};
    cubic(bell,{7,14},{6,12},{7,8});
    cubic(bell,{7,2.5f},{17,2.5f},{17,8});
    cubic(bell,{18,12},{17,14},{20,17});
    bell.push_back({4,17});
    auto clapper=arc({12,19},2,0,pi,12);
    Layer body{{std::move(bell),std::move(clapper)}};
    if(t==0.f)return {std::move(body)};
    const Point a{4,4}, b=a+Point{16,16}*t;
    body.mask={a,b,a};
    body.mask_radius=2.7f;
    body.mask_opacity=std::min(t*3.f,1.f);
    return {std::move(body),{{{a,b}},{},std::min(t*4.f,1.f)}};
}

inline Scene catalog_morph(Glyph from,Glyph to,float mix) {
    const auto progress=[&](Glyph a,Glyph b) {
        return from==a && to==b?mix:from==b && to==a?1.f-mix:-1.f;
    };
    if(const auto t=progress(Glyph::microphone,Glyph::microphone_muted);t>=0.f)return microphone_pose(t);
    if(const auto t=progress(Glyph::send,Glyph::stop);t>=0.f)return send_pose(t);
    if(const auto t=progress(Glyph::bell,Glyph::bell_off);t>=0.f)return bell_pose(t);
    return directional_morph(from,to,mix);
}

inline Scene catalog_shape(Glyph glyph) {
    switch(glyph) {
    case Glyph::arrow_right: return directional_pose(false,0.f);
    case Glyph::arrow_down: return directional_pose(false,1.f);
    case Glyph::arrow_left: return directional_pose(false,2.f);
    case Glyph::arrow_up: return directional_pose(false,3.f);
    case Glyph::chevron_right: return directional_pose(true,0.f);
    case Glyph::chevron_down: return directional_pose(true,1.f);
    case Glyph::chevron_left: return directional_pose(true,2.f);
    case Glyph::chevron_up: return directional_pose(true,3.f);
    case Glyph::ellipsis: return {{{{{5,12},{5,12}},{{12,12},{12,12}},{{19,12},{19,12}}}}};
    case Glyph::external_link: return external_link_pose(0.f);
    case Glyph::menu: return {{{{{4,6},{20,6}},{{4,12},{20,12}},{{4,18},{20,18}}}}};
    case Glyph::home: return {{{{{3,11},{12,4},{21,11}},{{6,9},{6,20},{10,20},{10,15},{14,15},{14,20},{18,20},{18,9}}}}};
    case Glyph::copy: return {{{rounded_frame(9,9,21,21,2),{{15,6},{15,4},{3,4},{3,16},{6,16}}}}};
    case Glyph::edit: return {{{{{4,20},{5,14},{16,3},{21,8},{10,19},{4,20}},{{13,6},{18,11}}}}};
    case Glyph::trash: return {{{{{3,6},{21,6}},{{9,6},{9,3},{15,3},{15,6}},{{6,6},{7,21},{17,21},{18,6}},{{10,10},{10.5f,17}},{{14,10},{13.5f,17}}}}};
    case Glyph::save: return {{{{{4,4},{16,4},{20,8},{20,20},{4,20},{4,4}},{{8,4},{8,10},{15,10},{15,4}},{{8,20},{8,14},{16,14},{16,20}}}}};
    case Glyph::undo: case Glyph::redo: {
        Path arrow{{4,10},{13,10}};
        cubic(arrow,{22,10},{22,19},{14,20});
        Layer icon{{std::move(arrow),{{9,5},{4,10},{9,15}}}};
        if(glyph==Glyph::redo)for(auto& path:icon.paths)for(auto& p:path)p.x=24-p.x;
        return {std::move(icon)};
    }
    case Glyph::file: return {{{{{5,3},{14,3},{19,8},{19,21},{5,21},{5,3}},{{14,3},{14,8},{19,8}}}}};
    case Glyph::folder: return {{{{{3,5},{9,5},{12,8},{21,8},{21,19},{3,19},{3,5}}}}};
    case Glyph::download: case Glyph::upload: {
        const auto tip=glyph==Glyph::download?15.f:4.f, tail=glyph==Glyph::download?4.f:15.f;
        const auto wings=glyph==Glyph::download?10.f:9.f;
        return {{{{{4,15},{4,20},{20,20},{20,15}},{{12,tail},{12,tip}},{{7,wings},{12,tip},{17,wings}}}}};
    }
    case Glyph::paperclip: {
        Path paperclip{{15.8f,8.2f},{9.2f,14.8f}};
        cubic(paperclip,{7.1f,16.9f},{10.0f,19.5f},{12.0f,17.5f});
        paperclip.push_back({19,10.5f});
        cubic(paperclip,{23,6.5f},{17.3f,1.3f},{13.6f,5.f});
        paperclip.push_back({5.5f,13.1f});
        cubic(paperclip,{.9f,17.7f},{7.f,23.5f},{11.4f,19.1f});
        return {{{std::move(paperclip)}}};
    }
    case Glyph::link: {
        Path a{{13.5f,8},{16,5.5f}};
        cubic(a,{20.5f,1},{25,7.5f},{20,12});
        a.push_back({17.5f,14.5f});
        auto b=a;
        for(auto& p:b)p={24-p.x,24-p.y};
        return {{{std::move(a),std::move(b),{{8.5f,15.5f},{15.5f,8.5f}}}}};
    }
    case Glyph::info: return {{{arc({12,12},9,0,2*pi),{{12,8},{12,8}},{{12,11},{12,16}}}}};
    case Glyph::help: {
        Path question{{9,9}};
        cubic(question,{9,6},{15,6},{15,9});
        cubic(question,{15,11},{12,11},{12,14});
        return {{{arc({12,12},9,0,2*pi),std::move(question),{{12,17},{12,17}}}}};
    }
    case Glyph::warning: return {{{{{12,3},{21,20},{3,20},{12,3}},{{12,9},{12,13}},{{12,16.5f},{12,16.5f}}}}};
    case Glyph::error: return {{{arc({12,12},9,0,2*pi),{{9,9},{15,15}},{{15,9},{9,15}}}}};
    case Glyph::loading: return {{{arc({12,12},8,-pi*.5f,pi*1.04f)}}};
    case Glyph::filter: return {{{{{3,5},{21,5},{14,13},{14,19},{10,21},{10,13},{3,5}}}}};
    case Glyph::bell: return bell_pose(0);
    case Glyph::bell_off: return bell_pose(1);
    case Glyph::microphone: return microphone_pose(0);
    case Glyph::microphone_muted: return microphone_pose(1);
    case Glyph::waveform: return {{{{{4,10},{4,14}},{{8,7},{8,17}},{{12,4},{12,20}},{{16,7},{16,17}},{{20,10},{20,14}}}}};
    case Glyph::send: return send_pose(0);
    case Glyph::stop: return send_pose(1);
    case Glyph::message_circle: {
        Path bubble=arc({12,11.5f},8,-pi*.72f,pi*.71f,40);
        bubble.push_back({4,21});
        bubble.push_back(on_circle({12,11.5f},8,pi*.88f));
        auto tail=arc({12,11.5f},8,pi*.88f,pi*1.28f,15);
        bubble.insert(bubble.end(),tail.begin()+1,tail.end());
        return {{{std::move(bubble)}}};
    }
    case Glyph::code: return {{{{{8,7},{3,12},{8,17}},{{16,7},{21,12},{16,17}},{{14.5f,4},{9.5f,20}}}}};
    case Glyph::brain: {
        Path l{{12,5}};
        cubic(l,{9,1},{5,4},{6,7});
        cubic(l,{2.5f,7},{2.5f,12},{4.5f,13});
        cubic(l,{2.5f,17},{6,19},{7,18});
        cubic(l,{7,22},{12,22},{12,18});
        auto r=l;
        for(auto& p:r)p.x=24-p.x;
        Path fold{{6,7}};
        cubic(fold,{6,9},{9,9},{9,11});
        auto other=fold;
        for(auto& p:other)p.x=24-p.x;
        return {{{std::move(l),std::move(r),{{12,5},{12,18}},std::move(fold),std::move(other),{{6,15},{7,18}},{{18,15},{17,18}}}}};
    }
    case Glyph::repeat: return {{{{{4,10},{4,7},{20,7}},{{17,4},{20,7},{17,10}},{{20,14},{20,17},{4,17}},{{7,14},{4,17},{7,20}}}}};
    case Glyph::shuffle: return {{{{{3,6},{7,6},{17,18},{21,18}},{{3,18},{7,18},{10,14}},{{14,10},{17,6},{21,6}},{{18,3},{21,6},{18,9}},{{18,15},{21,18},{18,21}}}}};
    default: return {};
    }
}
