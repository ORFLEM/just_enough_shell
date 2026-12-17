#ifdef NDEBUG
#undef NDEBUG
#endif
#include "app/config_v2.hpp"
#include "jes_lib/plugin_config.hpp"
#include <cassert>
#include <fstream>
#include <stdexcept>
#include <unistd.h>

namespace {
using namespace std::string_view_literals;

struct TempDirectory {
    std::filesystem::path path;
    TempDirectory() {
        auto pattern=(std::filesystem::temp_directory_path()/"jes-config-test.XXXXXX").string();
        if (!::mkdtemp(pattern.data())) throw std::runtime_error("mkdtemp failed");
        path=pattern;
    }
    ~TempDirectory() {
        std::error_code ec;
        std::filesystem::remove_all(path,ec);
    }
};

bool has(const JES::ConfigDiagnostics& diagnostics, std::string_view text) {
    return std::ranges::any_of(diagnostics.messages,[&](const auto& issue) {
        return issue.find(text)!=std::string::npos;
    });
}

} // namespace

int main() {
    TempDirectory dir;
    const auto config=dir.path/"config.toml", plugins=dir.path/"plugins.toml";
    const auto main=toml::parse(R"(
[bar]
height = 30
position = false
posiiton = "left"
[plugins]
config = "plugins.toml"
enable-foldres = true
[other]
local-extension = true
[[plugin]]
name = "old"
active = true
)"sv);
    const auto load=[&] { return JES::PluginConfig::load(main,config); };
    auto p=load();
    assert(has(p.diagnostics,"plugin file is missing"));
    assert(has(p.diagnostics,"enable-foldres"));
    assert(!p.find("old"));
    std::ofstream(plugins) << R"(
[plugin]
bad-record = 2
[plugin.good]
uuid = "11111111-2222-4333-8444-555555555555"
active = true
popup_input = "not a bool"
own-setting = 5
[plugin.second]
uuid = "99999999-2222-4333-8444-555555555555"
active = true
)";
    p=load();
    assert(has(p.diagnostics,"plugin.bad-record"));
    assert(has(p.diagnostics,"plugin.good.popup_input"));
    assert(!has(p.diagnostics,"own-setting"));
    assert(p.find_exact("11111111-2222-4333-8444-555555555555")->active);
    assert(p.find_exact("99999999-2222-4333-8444-555555555555")->active);
    assert(!p.find("bad-record"));
    const auto projected=JES::app::config_v2::settings(main,config,p.diagnostics);
    assert(projected["barHeight"].value_or(0)==30);
    assert(!projected.contains("bar-position"));
    assert(has(p.diagnostics,"wrong type for [bar].position"));
    assert(has(p.diagnostics,"unknown key [bar].posiiton"));
    assert(!has(p.diagnostics,"local-extension"));
    std::ofstream(plugins) << "[[plugin]]\nname='wrong'\nactive=true\n";
    p=load();
    assert(has(p.diagnostics,"not [[plugin]]"));
    assert(p.entries.empty());
    std::ofstream(plugins) << "[plugin.invalid\n";
    p=load();
    assert(has(p.diagnostics,"invalid TOML at line"));
    assert(p.entries.empty());
    std::ofstream(plugins) << "# Intentionally empty.\n";
    p=load();
    assert(!has(p.diagnostics,"plugins.toml"));
    assert(p.entries.empty());
    p=JES::PluginConfig::load(toml::parse("[[plugin]]\nname='legacy'\nactive=true\n"sv),config);
    assert(p.find("legacy")->active);
}
