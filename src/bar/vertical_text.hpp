#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace JES::vertical_bar {
inline std::vector<std::string> glyphs(std::string_view text,std::size_t limit) {
    std::vector<std::string> out;
    if(!limit)return out;
    for (std::size_t i=0;i<text.size();){
        const unsigned char c=text[i];
        // Preserve UTF-8 code points when stacking ordinary text.
        const std::size_t n=c<0x80?1:c<0xe0?2:c<0xf0?3:4;
        if(i+n>text.size())break;
        if(out.size()==limit){out.back()="…";break;}
        if(c>=32 && c!=127)out.emplace_back(text.substr(i,n));
        i+=n;
    }
    return out;
}

inline std::vector<std::string> temperature_rows(std::string_view text) {
    constexpr std::string_view unit="°C";
    if(!text.ends_with(unit)) return glyphs(text,6);
    auto rows=glyphs(text.substr(0,text.size()-unit.size()),5);
    rows.emplace_back(unit);
    return rows;
}
} // namespace JES::vertical_bar
