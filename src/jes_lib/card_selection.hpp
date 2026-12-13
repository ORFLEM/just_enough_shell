#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>

namespace JES {
struct CardSelection {
    std::optional<std::size_t> index;
    void clear() { index.reset(); }
    bool click(std::size_t i, std::size_t count) {
        if (i>=count) return false;
        if (index==i) return true;
        index=i;
        return false;
    }
    void move(int dx, int dy, std::size_t columns, std::size_t count) {
        if (!count || !columns) { clear(); return; }
        if (!index || *index>=count) { index=0; return; }
        auto row=*index/columns, column=*index%columns;
        if (dy<0 && row) --row;
        if (dy>0 && row<(count-1)/columns) ++row;
        const auto row_size=std::min(columns,count-row*columns);
        column=std::min(column,row_size-1);
        if (dx<0 && column) --column;
        if (dx>0 && column+1<row_size) ++column;
        index=row*columns+column;
    }
};
}
