// Included by geometry.hpp once path primitives are defined.
// IDs 24/25 are the shared transport actions. IDs 50–56 are non-bar UI.
inline Scene make_nonbar_glyph(int id) {
    Layer icon;
    switch(id) {
    case 24: {
        Path p{{7,5.5f}};
        cubic(p,{7,4.2f},{8,4.0f},{9,4.6f});
        p.push_back({19,11});
        cubic(p,{20,11.6f},{20,12.4f},{19,13});
        p.push_back({9,19.4f});
        cubic(p,{8,20},{7,19.8f},{7,18.5f});
        p.push_back({7,5.5f});
        icon.paths={std::move(p)};
        break;
    }
    case 25:
        icon.paths={{{8,5},{8,19}},{{16,5},{16,19}}};
        break;
    case 50:
    case 51: {
        Path p{{10,7}};
        cubic(p,{10,6},{11,5.7f},{11.8f,6.2f});
        p.push_back({19.8f,11.3f});
        cubic(p,{20.6f,11.8f},{20.6f,12.2f},{19.8f,12.7f});
        p.push_back({11.8f,17.8f});
        cubic(p,{11,18.3f},{10,18},{10,17});
        p.push_back({10,7});
        icon.paths={{{5,6},{5,18}},std::move(p)};
        if(id==50)for(auto& path:icon.paths)for(auto& at:path)at.x=24-at.x;
        break;
    }
    case 52: icon.paths={{{14.5f,6},{8.5f,12},{14.5f,18}}}; break;
    case 53: icon.paths={{{9.5f,6},{15.5f,12},{9.5f,18}}}; break;
    case 54:
        icon.paths={arc({12,12},7.5f,-.2f,pi*1.52f),{{12.4f,2},{16,4.5f},{12.3f,7}}};
        break;
    case 55: {
        Path p{{9,4}};
        p.push_back({6,4});
        cubic(p,{4.9f,4},{4,4.9f},{4,6});
        p.push_back({4,18});
        cubic(p,{4,19.1f},{4.9f,20},{6,20});
        p.push_back({9,20});
        icon.paths={std::move(p),{{9,12},{20,12}},{{16,8},{20,12},{16,16}}};
        break;
    }
    case 56: {
        Path p{{6,11},{18,11}};
        cubic(p,{19.1f,11},{20,11.9f},{20,13});
        p.push_back({20,19}); cubic(p,{20,20.1f},{19.1f,21},{18,21});
        p.push_back({6,21}); cubic(p,{4.9f,21},{4,20.1f},{4,19});
        p.push_back({4,13}); cubic(p,{4,11.9f},{4.9f,11},{6,11});
        auto bow=arc({12,8},4,pi,2*pi);
        bow.insert(bow.begin(),{8,11});bow.push_back({16,11});
        icon.paths={std::move(p),std::move(bow)};
        break;
    }
    default: return {};
    }
    return {std::move(icon)};
}
