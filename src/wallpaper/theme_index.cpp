#include "jes_lib/spectralium_tengine.hpp"
#include "wallpaper/media_roots.hpp"
#include "wallpaper/wall_catalog.hpp"
#include "wallpaper/video_theme.hpp"
#include <nlohmann/json.hpp>
#include <charconv>
#include <chrono>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iostream>
#include <numeric>
#include <unordered_map>
#include <poll.h>
#include <spawn.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
namespace {
namespace fs = std::filesystem;
namespace sp = spectralium;
using Json = nlohmann::json;
using Clock = std::chrono::steady_clock;
constexpr std::string_view revision = "spectralium-v0.9-rc3-static-v1";
constexpr off_t max_catalog_bytes = 32 * 1024 * 1024;

struct Fd {
    int value;
    explicit Fd(int fd) : value(fd) {}
    ~Fd() { if (value >= 0) close(value); }
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
    explicit operator bool() const { return value >= 0; }
};
struct TempFile {
    std::string name;
    ~TempFile() { if (!name.empty()) unlink(name.c_str()); }
};

bool same_file(const struct stat& a, const struct stat& b) {
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino && a.st_size == b.st_size &&
           a.st_mtim.tv_sec == b.st_mtim.tv_sec && a.st_mtim.tv_nsec == b.st_mtim.tv_nsec &&
           a.st_ctim.tv_sec == b.st_ctim.tv_sec && a.st_ctim.tv_nsec == b.st_ctim.tv_nsec;
}
Json file_stamp(const struct stat& a) {
    return Json::array({a.st_size, a.st_mtim.tv_sec, a.st_mtim.tv_nsec,
                         a.st_ctim.tv_sec, a.st_ctim.tv_nsec});
}
bool known_tag(const Json& tag) {
    return tag == "mono" || tag == "mono_accent" || tag == "foggy_mono" ||
           tag == "duo" || tag == "color";
}
bool still(const fs::path& path) {
    auto ext = path.extension().string();
    for (auto& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".webp";
}

bool read_pixels(const fs::path& path, int side, std::span<uint8_t> rgb,
                 const std::string& prefix = {}, bool both = false) {
    const auto dimension = std::to_string(side);
    const auto scale = "scale=" + dimension + ":" + dimension + ":flags=area";
    std::vector<std::string> arguments{"ffmpeg", "-nostdin", "-v", "quiet", "-filter_threads", "1",
        "-filter_complex_threads", "1", "-threads", "1", "-protocol_whitelist", "file,pipe", "-i", path.string()};
    if (both) {
        // Decode the original only once. The two RGB24 outputs are packed side
        // by side. Explicit format negotiation gives the same RGB bytes as
        // independently scaling the original and the center-cover crop.
        const auto graph = "[0:v:0]split=2[a][b];[a]" + scale + ",format=rgb24[x];[b]" +
            prefix + scale + ",format=rgb24[y];[x][y]hstack=inputs=2[out]";
        arguments.insert(arguments.end(), {"-filter_complex", graph, "-map", "[out]"});
    } else {
        arguments.insert(arguments.end(), {"-map", "0:v:0", "-vf", prefix + scale});
    }
    arguments.insert(arguments.end(), {"-frames:v", "1", "-pix_fmt", "rgb24", "-threads:v", "1",
        "-f", "rawvideo", "-"});
    std::vector<char*> argv;
    for (auto& arg : arguments) argv.push_back(arg.data());
    argv.push_back(nullptr);
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) < 0) return false;
    Fd rd(fds[0]);
    pid_t pid{};
    {
        Fd wr(fds[1]);
        posix_spawn_file_actions_t actions;
        if (posix_spawn_file_actions_init(&actions)) return false;
        int err = posix_spawn_file_actions_adddup2(&actions, wr.value, STDOUT_FILENO);
        if (!err) err = posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        if (!err) err = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&actions);
        if (err) {
            if (err == ENOENT) throw std::runtime_error("ffmpeg not found");
            return false;
        }
    }
    const auto deadline = Clock::now() + std::chrono::seconds(30);
    std::size_t offset = 0;
    while (offset < rgb.size() && Clock::now() < deadline) {
        pollfd ready{rd.value, POLLIN, 0};
        auto wait_ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
        const int rv = poll(&ready, 1, static_cast<int>(std::max(0l, wait_ms)));
        if (rv < 0 && errno == EINTR) continue;
        if (rv <= 0) break;
        const auto n = read(rd.value, rgb.data() + offset, rgb.size() - offset);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        offset += static_cast<std::size_t>(n);
    }
    int status{};
    while (Clock::now() < deadline) {
        const auto done = waitpid(pid, &status, WNOHANG);
        if (done == pid) return offset == rgb.size() && WIFEXITED(status) && WEXITSTATUS(status) == 0;
        if (done < 0 && errno != EINTR) return false;
        // The size can be complete slightly before ffmpeg exits.
        if (done == 0) usleep(1000);
    }
    kill(pid, SIGKILL);
    while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
    return false;
}

std::string_view classify(const fs::path& path, const std::string& crop) {
    // Mirrors wallpaper.cpp::analyze_native: the full image's sparse accent can
    // override crop classification, and a 384x384 pass rescues fine details.
    std::array<uint8_t, sp::tengine::sample_bytes> rgb{}, visible{};
    std::array<uint8_t, 2 * sp::tengine::sample_bytes> pair{};
    if (read_pixels(path, 96, pair, crop, true)) {
        constexpr std::size_t row = sp::tengine::sample_width * 3;
        for (std::size_t y = 0; y < sp::tengine::sample_width; ++y) {
            std::copy_n(pair.data() + 2 * y * row, row, rgb.data() + y * row);
            std::copy_n(pair.data() + (2 * y + 1) * row, row, visible.data() + y * row);
        }
    } else if (!read_pixels(path, 96, rgb) || !read_pixels(path, 96, visible, crop)) {
        return {};
    }
    auto full = sp::analyze(rgb);
    std::vector<uint8_t> fine;
    if (!full.sparse_accent && full.chroma == 0 && sp::needs_fine_subject(rgb)) {
        fine.resize(384 * 384 * 3);
        if (read_pixels(path, 384, fine) && sp::fine_subject(fine, 384).sparse_accent)
            full.sparse_accent = true;
        fine.clear();
    }
    if (full.sparse_accent) return "mono_accent";
    const auto view = sp::analyze(visible);
    if (view.sparse_accent || (view.chroma == 0 && sp::needs_fine_subject(visible))) {
        fine.resize(384 * 384 * 3);
        if (!read_pixels(path, 384, fine, crop)) fine.clear();
    }
    return sp::tengine::flag(sp::tengine::inspect(visible, fine).kind);
}

void save(const fs::path& catalog, const struct stat* before, const std::string& content) {
    if (content.size() > static_cast<std::size_t>(max_catalog_bytes))
        throw std::runtime_error("new catalog exceeds the picker size limit");
    TempFile temp{catalog.string() + ".theme-index.XXXXXX"};
    Fd output(mkostemp(temp.name.data(), O_CLOEXEC));
    if (!output) { temp.name.clear(); throw std::runtime_error("cannot create temporary catalog"); }
    if (before && fchmod(output.value, before->st_mode & 0777)) throw std::runtime_error("cannot set catalog permissions");
    std::size_t pos = 0;
    while (pos < content.size()) {
        const auto n = write(output.value, content.data() + pos, content.size() - pos);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) throw std::runtime_error("cannot write catalog");
        pos += static_cast<std::size_t>(n);
    }
    if (fsync(output.value)) throw std::runtime_error("cannot sync catalog");
    if (before) {
        struct stat current{};
        if (lstat(catalog.c_str(), &current) || !same_file(*before, current))
            throw std::runtime_error("catalog changed during analysis; rerun to avoid overwriting it");
        if (rename(temp.name.c_str(), catalog.c_str())) throw std::runtime_error("cannot replace catalog");
        temp.name.clear();
    } else {
        // Publish the completed, mode-0600 file only if no one created the
        // catalog after scanning started: link never replaces an existing path.
        if (link(temp.name.c_str(), catalog.c_str()))
            throw std::runtime_error("cannot create themes index (destination may already exist)");
        if (unlink(temp.name.c_str()) == 0) temp.name.clear();
    }
    Fd dir(open(catalog.parent_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (dir) fsync(dir.value);
}

unsigned dimension(std::string_view text) {
    unsigned v{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), v);
    return error == std::errc{} && end == text.data() + text.size() && v > 0 && v <= 65535 ? v : 0;
}
 
Json load_locked(const Fd& fd, struct stat& before) {
    if (!fd || flock(fd.value, LOCK_EX | LOCK_NB))
        throw std::runtime_error("catalog unavailable or scan already in progress");
    if (fstat(fd.value, &before) || !S_ISREG(before.st_mode) || before.st_size <= 0 ||
        before.st_size > max_catalog_bytes) throw std::runtime_error("invalid catalog file");
    std::string raw(static_cast<std::size_t>(before.st_size), '\0');
    std::size_t loaded = 0;
    while (loaded < raw.size()) {
        const auto n = read(fd.value, raw.data() + loaded, raw.size() - loaded);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) throw std::runtime_error("cannot read catalog");
        loaded += static_cast<std::size_t>(n);
    }
    return Json::parse(raw);
}

std::string aspect_of(unsigned w, unsigned h) {
    const auto d = std::gcd(w, h);
    return std::to_string(w / d) + "/" + std::to_string(h / d);
}

std::string cover_crop(const std::string& aspect) {
    return "crop=w='min(iw,ih*(" + aspect + "))':h='min(ih,iw/(" + aspect + "))':exact=1,";
}

struct Counts {
    std::size_t analyzed = 0, cached = 0, failed = 0, skipped = 0;
    void print(const std::string& aspect) const {
        std::cout << Json{{"analyzed", analyzed}, {"cached", cached}, {"failed", failed},
                          {"skipped", skipped}, {"aspect", aspect}}.dump() << '\n';
    }
};

// Match the JPEG frame the wallpaper worker produces, then use its classifier.
std::string_view classify_video(const fs::path& path, const fs::path& jpeg, const std::string& aspect) {
    std::vector<std::string> args{"ffmpeg", "-nostdin", "-v", "quiet", "-y",
        "-protocol_whitelist", "file,pipe", "-threads", "1", "-i", path.string(),
        "-map", "0:v:0", "-frames:v", "1", "-q:v", "2", "-c:v", "mjpeg", "-f", "image2", "-update", "1", jpeg.string()};
    std::vector<char*> argv;
    for (auto& arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);
    pid_t pid{};
    const int err = posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ);
    if (err == ENOENT) throw std::runtime_error("ffmpeg not found");
    if (err) return {};
    const auto deadline = Clock::now() + std::chrono::seconds(30);
    int status{};
    for (;;) {
        const auto done = waitpid(pid, &status, WNOHANG);
        if (done == pid) break;
        if (done < 0 && errno != EINTR) return {};
        if (Clock::now() >= deadline) {
            kill(pid, SIGKILL);
            while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
            return {};
        }
        usleep(1000);
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status)) return {};
    std::array<uint8_t, sp::tengine::sample_bytes> rgb{};
    if (!read_pixels(jpeg, 96, rgb)) return {};
    return JES::video_theme::inspect(rgb,aspect,[&](std::span<uint8_t> bytes,int side,const std::string& crop) {
        return read_pixels(jpeg,side,bytes,crop);
    }).flag();
}

int video_index(int argc, char** argv) {
    if (argc < 7) throw std::runtime_error("video index requires an absolute output, dimensions and --video roots");
    constexpr std::string_view schema = "jes-wallpaper-themes-v1";
    constexpr std::string_view video_revision = "spectralium-first-jpeg-video-rc3-v2";
    namespace media = JES::wall_media;
    namespace catalog = JES::wall_catalog;
    const fs::path out = argv[2];
    const auto aspect = JES::video_theme::aspect(dimension(argv[3]),dimension(argv[4]));
    if (!out.is_absolute() || !out.has_filename() || aspect.empty())
        throw std::runtime_error("absolute output and valid output dimensions required");
    media::Roots videos, excluded;
    bool force = false;
    for (int i = 5; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--force") { force = true; continue; }
        if ((arg != "--video" && arg != "--exclude") || i + 1 == argc)
            throw std::runtime_error("expected --video <absolute directory> or --exclude <absolute directory>");
        const fs::path raw = argv[++i];
        const auto dir = raw.is_absolute() ? media::normalize(raw) : fs::path{};
        if (dir.empty()) throw std::runtime_error("absolute wallpaper directories required");
        (arg == "--video" ? videos : excluded).push_back(dir.string());
    }
    for (auto* roots : {&videos, &excluded}) {
        std::ranges::sort(*roots);
        roots->erase(std::unique(roots->begin(), roots->end()), roots->end());
    }
    if (std::ranges::none_of(videos, [](const auto& dir) {
        std::error_code ec;
        return fs::is_directory(dir, ec);
    })) throw std::runtime_error("none of the configured video roots are available");

    Fd fd(open(out.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    if (!fd && errno != ENOENT) throw std::runtime_error("themes index file unavailable");
    struct stat before{};
    Json old{{"schema",schema},{"rows",Json::array()}};
    if (fd) old = load_locked(fd, before);
    if (!old.is_object() || (catalog::str(old,"schema") != schema && catalog::str(old,"status") != "proposal_only") ||
        !old.contains("rows") || !old["rows"].is_array())
        throw std::runtime_error("not a JES wallpaper catalog");
    const Json context{{"revision",video_revision},{"aspect",aspect},{"video_roots",videos},{"excluded_roots",excluded}};
    const bool reusable = !force && old.contains("video_theme_index") && old["video_theme_index"] == context;
    std::unordered_map<std::string, const Json*> previous_rows;
    if (old.contains("video_rows") && old["video_rows"].is_array())
        for (const auto& row : old["video_rows"])
            if (const auto source=catalog::str(row,"source"); !source.empty())
                previous_rows.emplace(source, &row);
    const auto dir = fs::temp_directory_path();
    TempFile frame{(dir / "jes-video-index-XXXXXX").string()};
    { Fd temp(mkstemp(frame.name.data())); if (!temp) { frame.name.clear(); throw std::runtime_error("could not create private sample file"); } }
    errno = 0;
    (void)nice(10);
    Counts counts;
    std::vector<fs::path> paths;
    media::walk(videos, excluded, {}, [&](const fs::path& p) {
        if (catalog::video_file(p) && !catalog::hidden_path(p)) paths.push_back(p);
        else ++counts.skipped;
    });
    std::ranges::sort(paths);
    auto rows = Json::array();
    for (const auto& path : paths) {
        struct stat stamp{};
        if (stat(path.c_str(), &stamp) || !S_ISREG(stamp.st_mode)) { ++counts.failed; continue; }
        const auto name = path.string();
        try { (void)Json(name).dump(); } catch (const Json::type_error&) {
            ++counts.skipped; continue;
        }
        const auto fingerprint = file_stamp(stamp);
        const auto previous = previous_rows.find(name);
        auto row = previous==previous_rows.end() ? Json{{"source",name}} : *previous->second;
        if (reusable && catalog::valid_theme(catalog::str(row,"theme_type")) &&
            row.contains("theme_stamp") && row["theme_stamp"] == fingerprint) {
            rows.push_back(std::move(row));
            ++counts.cached;
            continue;
        }
        const auto tag = classify_video(path, frame.name, aspect);
        struct stat after{};
        if (tag.empty() || stat(path.c_str(), &after) || !same_file(stamp, after)) {
            row.erase("theme_type");
            row.erase("theme_stamp");
            // A failed color extraction should not discard manually reviewed cards.
            if (row.contains("card") || row.contains("private")) rows.push_back(std::move(row));
            ++counts.failed;
            continue;
        }
        row["theme_type"] = tag;
        row["theme_stamp"] = fingerprint;
        rows.push_back(std::move(row));
        ++counts.analyzed;
    }
    auto doc = old;
    doc["video_theme_index"] = context;
    doc["video_rows"] = std::move(rows);
    if (!fd || doc != old) save(out, fd ? &before : nullptr, doc.dump(2) + "\n");
    counts.print(aspect);
    return counts.failed && !counts.analyzed && !counts.cached ? 1 : 0;
}

int bootstrap(int argc, char** argv) {
    if (argc < 7) throw std::runtime_error("bootstrap requires an absolute output, dimensions and --image roots");
    constexpr std::string_view schema = "jes-wallpaper-themes-v1";
    const fs::path out = argv[2];
    const unsigned w = dimension(argv[3]), h = dimension(argv[4]);
    if (!out.is_absolute() || !out.has_filename() || !w || !h)
        throw std::runtime_error("absolute output and valid output dimensions required");
    namespace media = JES::wall_media;
    media::Roots images, excluded;
    bool force = false;
    for (int i = 5; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--force") { force = true; continue; }
        if ((arg != "--image" && arg != "--exclude") || i + 1 == argc)
            throw std::runtime_error("expected --image <absolute directory> or --exclude <absolute directory>");
        const fs::path raw = argv[++i];
        const auto dir = raw.is_absolute() ? media::normalize(raw) : fs::path{};
        if (dir.empty()) throw std::runtime_error("absolute wallpaper directories required");
        (arg == "--image" ? images : excluded).push_back(dir.string());
    }
    const auto order_roots = [](media::Roots& roots) {
        std::ranges::sort(roots);
        roots.erase(std::unique(roots.begin(), roots.end()), roots.end());
    };
    order_roots(images);
    order_roots(excluded);
    if (images.empty()) throw std::runtime_error("at least one --image directory is required");
    if (std::ranges::none_of(images, [](const auto& dir) {
        std::error_code ec;
        return fs::is_directory(dir, ec);
    })) throw std::runtime_error("none of the configured image roots are available");

    Fd fd(open(out.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    if (!fd && errno != ENOENT) throw std::runtime_error("themes index file unavailable");
    struct stat before{};
    Json old = Json::object();
    if (fd) {
        old = load_locked(fd, before);
        if (!old.is_object() || old.value("schema", "") != schema || !old.contains("rows") ||
            !old["rows"].is_array()) throw std::runtime_error("refusing to overwrite an existing non-bootstrap catalog");
    }
    const auto aspect = aspect_of(w, h), crop = cover_crop(aspect);
    const Json context{{"revision", revision}, {"aspect", aspect},
        {"image_roots", images}, {"excluded_roots", excluded}};
    const bool reusable = !force && old.contains("theme_index") && old["theme_index"] == context;
    std::unordered_map<std::string, const Json*> cached_rows;
    if (reusable) for (const auto& row : old["rows"]) {
        if (row.is_object() && row.contains("source") && row["source"].is_string() &&
            row.contains("theme_type") && known_tag(row["theme_type"]) && row.contains("theme_stamp"))
            cached_rows.emplace(row["source"].get<std::string>(), &row);
    }

    errno = 0;
    (void)nice(10);
    Counts counts;
    std::vector<fs::path> paths;
    media::walk(images, excluded, {}, [&](const fs::path& p) {
        if (still(p)) paths.push_back(p);
        else ++counts.skipped;
    });
    std::ranges::sort(paths);
    auto rows = Json::array();
    for (const auto& path : paths) {
        struct stat stamp{};
        if (stat(path.c_str(), &stamp) || !S_ISREG(stamp.st_mode)) { ++counts.failed; continue; }
        const auto name = path.string();
        // Non-UTF-8 paths can't be round-tripped by this JSON format.
        try { (void)Json(name).dump(); } catch (const Json::type_error&) {
            ++counts.skipped; continue;
        }
        const auto fingerprint = file_stamp(stamp);
        const auto previous = cached_rows.find(name);
        if (previous != cached_rows.end() && (*previous->second)["theme_stamp"] == fingerprint) {
            rows.push_back(*previous->second);
            ++counts.cached;
            continue;
        }
        const auto tag = classify(path, crop);
        struct stat after{};
        if (tag.empty() || stat(path.c_str(), &after) || !same_file(stamp, after)) {
            ++counts.failed;
            continue;
        }
        rows.push_back(Json{{"source", name}, {"theme_stamp", fingerprint}, {"theme_type", tag}});
        ++counts.analyzed;
    }
    auto doc = old;
    doc["schema"] = schema;
    doc["theme_index"] = context;
    doc["rows"] = std::move(rows);
    if (!fd || doc != old) save(out, fd ? &before : nullptr, doc.dump(2) + "\n");
    counts.print(aspect);
    return 0;
}
} // namespace

int main(int argc, char** argv) try {
    if (argc > 1 && std::string_view(argv[1]) == "--video-index") return video_index(argc, argv);
    if (argc > 1 && std::string_view(argv[1]) == "--bootstrap") return bootstrap(argc, argv);
    if (argc != 5 && (argc != 6 || std::string_view(argv[5]) != "--force")) {
        std::cerr << "usage: jes-theme-index <catalog.json> <wallpaper-root> <width> <height> [--force]\n"
            "       jes-theme-index --bootstrap <output.json> <width> <height> --image <root> ... [--exclude <root>] ... [--force]\n"
            "       jes-theme-index --video-index <index.json> <width> <height> --video <root> ... [--exclude <root>] ... [--force]\n";
        return 2;
    }
    const fs::path catalog = argv[1], requested_root = argv[2];
    const unsigned w = dimension(argv[3]), h = dimension(argv[4]);
    if (!catalog.is_absolute() || !requested_root.is_absolute() || !w || !h)
        throw std::runtime_error("absolute paths and valid output dimensions required");
    const auto root = fs::canonical(requested_root);
    if (!fs::is_directory(root)) throw std::runtime_error("wallpaper root is not a directory");
    const auto aspect = aspect_of(w, h), crop = cover_crop(aspect);
    Fd fd(open(catalog.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    struct stat before{};
    auto doc = load_locked(fd, before);
    if (!doc.is_object() || doc.value("status", "") != std::string_view("proposal_only") ||
        !doc.contains("rows") || !doc["rows"].is_array() || doc["rows"].empty())
        throw std::runtime_error("not a JES wallpaper catalog");
    errno = 0;
    (void)nice(10);
    const Json context{{"revision", revision}, {"aspect", aspect}, {"root", root.string()}};
    const bool reusable = argc == 5 && doc.contains("theme_index") && doc["theme_index"] == context;
    bool changed = !reusable;
    std::size_t analyzed = 0, cached = 0, failed = 0, skipped = 0;
    for (auto& row : doc["rows"]) {
        if (!row.is_object() || !row.contains("source") || !row["source"].is_string()) { ++skipped; continue; }
        const auto source = row["source"].get<std::string>();
        const fs::path rel(source);
        const auto clear = [&] {
            changed = row.erase("theme_type") != 0 || changed;
            changed = row.erase("theme_stamp") != 0 || changed;
        };
        if (rel.empty() || rel.is_absolute() || source.find(char(0)) != std::string::npos ||
            std::ranges::any_of(rel, [](const auto& part) { return part == "." || part == ".."; }) ||
            !still(rel)) { clear(); ++skipped; continue; }
        std::error_code ec;
        const auto path = fs::canonical(root / rel, ec);
        struct stat stamp{};
        if (ec || path != (root / rel) || !JES::wall_media::contains(root, path) ||
            stat(path.c_str(), &stamp) || !S_ISREG(stamp.st_mode)) { clear(); ++failed; continue; }
        const auto fingerprint = file_stamp(stamp);
        if (reusable && row.contains("theme_type") && known_tag(row["theme_type"]) &&
            row.contains("theme_stamp") && row["theme_stamp"] == fingerprint) { ++cached; continue; }
        const auto tag = classify(path, crop);
        struct stat after{};
        if (tag.empty() || stat(path.c_str(), &after) || !same_file(stamp, after)) {
            clear(); ++failed; continue;
        }
        row["theme_type"] = tag;
        row["theme_stamp"] = fingerprint;
        changed = true;
        ++analyzed;
    }
    if (!analyzed && !cached) throw std::runtime_error("no still wallpapers could be classified; catalog untouched");
    doc["theme_index"] = context;
    if (changed) save(catalog, &before, doc.dump(2) + "\n");
    std::cout << Json{{"analyzed", analyzed}, {"cached", cached}, {"failed", failed},
                      {"skipped", skipped}, {"aspect", aspect}}.dump() << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << "jes-theme-index: " << e.what() << '\n';
    return 1;
}
