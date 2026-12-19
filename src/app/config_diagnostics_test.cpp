#ifdef NDEBUG
#undef NDEBUG
#endif
#include "app/config_v2.hpp"
#include "app/config_dycon.hpp"
#include "launch/outline_icon_pack.hpp"
#include "app/config_timezone.hpp"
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
    {
        using JES::app::config_timezone::read;
        JES::ConfigDiagnostics diagnostics;
        assert(!read(toml::parse("[other]\ntimezone=''\n"sv),config,diagnostics));
        assert(diagnostics.messages.empty());
        const auto zone=read(toml::parse("[other]\ntimezone='Asia/Tomsk'\n"sv),config,diagnostics);
        assert(zone && zone->name=="Asia/Tomsk");
        JES::app::config_timezone::apply(zone);
        const std::time_t epoch=1704067200; // 2024-01-01 00:00 UTC
        std::tm local{};
        assert(localtime_r(&epoch,&local) && local.tm_hour==7);
        assert(!read(toml::parse("[other]\ntimezone='Asia/Bogus'\n"sv),config,diagnostics));
        assert(!read(toml::parse("[other]\ntimezone=7\n"sv),config,diagnostics));
        assert(!read(toml::parse("[other]\ntimezone='../localtime'\n"sv),config,diagnostics));
        assert(has(diagnostics,"[other].timezone"));
    }
    {
        using JES::app::config_dycon::read;
        const auto pack=dir.path/"custom", builtin=dir.path/"builtin";
        std::filesystem::create_directory(pack);
        std::filesystem::create_directory(builtin);
        std::ofstream(pack/"org.example.Editor.svg") << "<svg/>";
        std::ofstream(pack/"globe.svg") << "<svg/>"; // Not an app-specific match.
        std::ofstream(builtin/"globe.svg") << "<svg/>";
        std::ofstream(dir.path/"outside.svg") << "<svg/>";
        JES::ConfigDiagnostics diagnostics;
        const auto defs=read(toml::parse(""sv),config,diagnostics);
        assert(defs.monocolor_icons.empty() && defs.animation.animated && defs.animation.transitions);
        const auto custom=read(toml::parse(R"(
[dycon]
monocolor-icons="custom"
animated=false
transitions=true
)"sv),config,diagnostics);
        assert(custom.monocolor_icons==pack && !custom.animation.animated && custom.animation.transitions);
        assert(diagnostics.messages.empty());
        const auto bad=read(toml::parse(R"(
[dycon]
monocolor-icons="missing"
animated="false"
transitions=false
)"sv),config,diagnostics);
        assert(bad.monocolor_icons.empty() && bad.animation.animated && !bad.animation.transitions);
        assert(has(diagnostics,"[dycon].monocolor-icons") && has(diagnostics,"[dycon].animated"));
        using JES::outline_icon_path;
        assert(outline_icon_path(pack,builtin,"globe","org.example.Editor.desktop")==pack/"org.example.Editor.svg");
        assert(outline_icon_path(pack,builtin,"globe","unknown.desktop")==builtin/"globe.svg");
        assert(outline_icon_path(pack,builtin,"globe","../outside")==builtin/"globe.svg");
        assert(outline_icon_path({},builtin,"globe","org.example.Editor")==builtin/"globe.svg");
    }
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
