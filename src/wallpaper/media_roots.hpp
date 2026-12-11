#pragma once

#include <filesystem>
#include <stop_token>
#include <string>
#include <unordered_set>
#include <vector>

namespace JES::wall_media {
namespace fs = std::filesystem;
using Roots = std::vector<std::string>;

inline fs::path normalize(const fs::path& input) {
    if (input.empty()) return {};
    std::error_code ec;
    auto absolute = fs::absolute(input, ec);
    if (ec) return {};
    auto result = fs::weakly_canonical(absolute, ec);
    if (ec) result = absolute.lexically_normal();
    while (result != result.root_path() && !result.has_filename()) result = result.parent_path();
    return result;
}

inline bool contains(const fs::path& root, const fs::path& path) {
    auto part = path.begin();
    for (const auto& wanted : root) {
        if (part == path.end() || *part != wanted) return false;
        ++part;
    }
    return !root.empty();
}

using Paths = std::unordered_set<fs::path>;
inline Paths normalized(const Roots& roots) {
    Paths out;
    for (const auto& root : roots)
        if (auto path = normalize(root); !path.empty()) out.insert(std::move(path));
    return out;
}

// Opposite roots entered beneath a configured root own that subtree. If
// a path is deliberately configured in both lists, both extension filters
// can use it. A more specific explicit root can re-enter a pruned tree.
template<class Callback>
void walk(const Roots& own, const Roots& other, std::stop_token stop, Callback visit) {
    const auto roots = normalized(own), opposite = normalized(other);
    Paths visited, files;
    const auto eligible_link = [&](const fs::path& path) {
        const auto target = normalize(path);
        fs::path own_root, opposite_root;
        for (const auto& root : roots)
            if (contains(root,target) && root.native().size()>own_root.native().size()) own_root=root;
        for (const auto& root : opposite)
            if (contains(root,target) && root.native().size()>opposite_root.native().size()) opposite_root=root;
        return !own_root.empty() && own_root.native().size()>=opposite_root.native().size();
    };

    std::vector<fs::path> pending(roots.begin(), roots.end());
    while (!pending.empty() && !stop.stop_requested()) {
        auto dir = std::move(pending.back());
        pending.pop_back();
        if (!visited.insert(dir).second) continue;
        std::error_code ec;
        for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end && !stop.stop_requested(); it.increment(ec)) {
            const auto& entry = *it;
            auto path = entry.path();
            std::error_code status_error;
            const auto status = entry.symlink_status(status_error);
            if (status_error) continue;
            if (fs::is_directory(status)) {
                if (!opposite.contains(path) || roots.contains(path)) pending.push_back(std::move(path));
                continue;
            }
            if (!fs::is_regular_file(status)) {
                // Don't descend into directory links (cycles and escapes).
                if (!fs::is_symlink(status) || !entry.is_regular_file(status_error) ||
                    status_error || !eligible_link(path)) continue;
                path=normalize(path);
            }
            if (!path.empty() && files.insert(path).second) visit(path);
        }
    }
}
}
