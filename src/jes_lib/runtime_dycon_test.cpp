#include "bar/popups/center_plugins.hpp"
#include "bar/active_window.hpp"
#include "bar/keyboard_layout.hpp"
#include "bar/vertical_text.hpp"
#include "jes_layout.hpp"
#include "vars.hpp"
#include "jes_lib/external_addons.hpp"
#include <fontconfig/fontconfig.h>
#include <fstream>
#include <stdexcept>
#include <thread>

namespace fs=std::filesystem;
using JES::dycon::Glyph;
using namespace JES::plugin_dycon;

static void check(bool result,const char* why) {
    if(!result) throw std::runtime_error(why);
}
static const vw::Raster& sole(const vw::Scene& scene) {
    check(scene.rasters.size()==1,"native icon did not draw one raster");
    const auto& raster=scene.rasters.front();
    check(raster.rgba && raster.width==36 && raster.height==36 && raster.use_tint,
          "expected tintable 18px Dycon icon");
    return raster;
}

static void check_icon_preview() {
    IconPreviewState state;
    check(state.target(true)==0.,"preview starts at original icon");
    state.hover(true);
    check(state.target(true)==.5 && state.target(false)==0.,"hover only previews with motion");
    state.toggle();
    check(state.target(true)==1.,"click reaches the partner even while hovered");
    state.hover(false);
    check(state.target(true)==1.,"leaving does not undo the click");
    state.hover(true);
    check(state.target(true)==.5 && state.target(false)==1.,"hover previews the reverse");
    state.toggle();
    check(state.target(true)==0.,"second click reaches the original icon");
}

static void check_active_window_geometry() {
    namespace S=JES::spectralium;
    namespace A=JES::bar_window;
    const auto original=JES::theme;
    for(float margin:{0.f,3.f,6.f}) {
        JES::theme.margins=margin;
        vw::Scene scene;
        vw::Ui ui(scene);
        vw::Widget coordinates, title;
        const facet::Children pair([&](vw::Ui& u) {
            coordinates=S::Rectangle(u,{.width=70.f,.height=24.f,.depth=0.f});
            title=A::ActiveWindow(u,{.title="ChatGPT",.show_label=true,
                .width=75.f,.height=24.f,.icon_size=16.f,.inset=margin});
            return std::vector{coordinates,title};
        },ui);
        S::Row(ui,{.spacing=4.f,.place={.x=10.f,.y=margin}},pair);
        const auto& c=scene.rectangles.at(coordinates.begin);
        const auto& a=scene.rectangles.at(title.begin);
        check(std::abs(a.y-c.y)<.01f,"AW adds an extra vertical margin inside Row");
        check(std::abs(a.x-c.x-c.width-4.f)<.01f,"AW adds an extra horizontal margin inside Row");
        const auto placed=A::ActiveWindow(ui,{.title="App",.place={.x=13.f,.y=50.f},.width=24.f,.height=24.f,.icon_size=16.f});
        const auto& explicit_box=scene.rectangles.at(placed.begin);
        check(explicit_box.x==13.f && explicit_box.y==50.f,"AW lost explicit compact or vbar placement");

        check(A::inline_extent(24,60,55,0)==24 && A::inline_extent(24,60,55,.5f)==42
            && A::inline_extent(24,60,55,1)==55,"AW reveal must grow inside its bar lane");
        check(A::upright_rows("Foot",4)==std::vector<std::string>{"F","o","o","t"},
            "vbar AW letters must remain upright in separate rows");
        check(A::upright_rows("é界",2)==std::vector<std::string>{"é","界"},
            "vbar AW split a UTF-8 grapheme");
        const auto before=scene.rasters.size();
        const auto strip=A::ActiveWindow(ui,{.title="Foot",.show_label=true,
            .place={.x=13.f,.y=90.f},.width=26.f,.height=24.f+4*17.f+3.f,.icon_size=16.f,.inset=3.f,
            .vertical_base=24.f,.vertical_step=17.f,.vertical_font=14.f,.vertical_rows=4});
        const auto& box=scene.rectangles.at(strip.begin);
        check(scene.rasters.size()==before+5,"vbar AW needs four upright glyphs plus the icon");
        float previous=box.y+24.f-1.f;
        for(std::size_t i=before+1;i<scene.rasters.size();++i) {
            const auto& raster=scene.rectangles.at(scene.rasters[i].carrier);
            check(raster.y>previous && raster.y+raster.height<=box.y+box.height+.01f
                && raster.x>=box.x && raster.x+raster.width<=box.x+box.width+.01f,
                "vbar AW column escaped the rail or drew out of order");
            previous=raster.y;
        }
    }
    JES::theme=original;
    using JES::vertical_bar::temperature_rows;
    check(temperature_rows("-9°C")==std::vector<std::string>{"-","9","°C"},"°C must be one vbar row");
    check(temperature_rows("0°C")==std::vector<std::string>{"0","°C"},"0°C split incorrectly");
    check(temperature_rows("-12.5°C").back()=="°C","decimal weather lost its unit");
}

int main(int argc,char** argv) {
    check(argc==3,"pass the shipped Dycon example and bundled font directory");
    // Match the shipped default face even in a container without system fonts.
    // Avoid loading host aliases or substitute faces with different ink bounds.
    auto* config=FcConfigCreate();
    check(config,"could not allocate the Dycon Fontconfig fixture");
    const bool ready=FcConfigAppFontAddDir(config,reinterpret_cast<const FcChar8*>(argv[2]))
        && FcConfigSetCurrent(config);
    FcConfigDestroy(config);
    check(ready,"could not load the bundled Dycon test fonts");
    check_active_window_geometry();
    check_icon_preview();
    JES::VarsData media;
    const auto artist = [&](const std::string& value) {
        media.plr["artist"] = value;
        return media.get_plr_artist_short();
    };
    check(artist("123456789012345") == "123456789012345", "15 ASCII characters must fit");
    check(artist("1234567890123456") == "123456789012…", "ASCII truncation changed");
    check(artist("Кино и Машина") == "Кино и Машина", "short Cyrillic name was truncated");
    check(artist("12345678901я5678") == "12345678901я…", "cut inside a Cyrillic character");
    check(artist("12345678901界5678") == "12345678901界…", "cut inside a CJK character");
    check(artist("12345678901é5678") == "12345678901é…", "cut a combining mark");
    check(artist("12345678901👩‍🎤5678") == "12345678901👩‍🎤…", "cut an emoji sequence");

    using JES::keyboard_layout::display;
    check(display(" Custom layout ")=="Custom layout","unknown layout name was mangled");
    check(display("qp")=="QP" && display("  ").empty(),"unknown ID or empty layout fallback");
#ifdef JES_HAVE_XKBREGISTRY
    check(display("us")=="EN" && display("English (UK)")=="EN","English XKB metadata");
    check(display("Russian")=="RU" && display("en_US")=="EN","legacy name and locale");
    check(display("br")=="PT" && display("Japanese")=="JA" && display("ua")=="UK","XKB brief is not the country code");
    check(display("ru","phonetic")=="RU" && display("us(intl)")=="EN","XKB variants");
#endif
    const std::string source=R"(
      let [ JES.dycon as D ] in
      view Icon(name, previous, progress, time) {
        D.Icon(name: name, previous: previous, progress: progress, time: time, color: "fontDark",
               place: { x: 4, y: 5 })
      }
      view Link(motion) { D.Icon(name: "external-link", motion: motion) }
      view Preview(name) {
        D.Preview(name: name, tag: name, size: 18, width: 76, height: 48, icon_y: 4,
                  place: { x: 4, y: 5 })
      }
      view Volume(level, muted) { D.Volume(level: level, muted: muted) }
    )";
    auto plugin=facet::Plugin::parse(source);
    JES::CenterPlugins::attach_ui(plugin,"test.dycon.");
    auto build=[&](const char* view,facet::Arguments args) {
        vw::Scene scene; vw::Ui ui(scene);
        plugin.view(ui,view,args);
        return scene;
    };
    auto icon=[&](const char* name,const char* previous,float progress,const char* time="") {
        const std::array<facet::Value,4> args{name,previous,progress,time};
        return build("Icon",args);
    };
    auto volume=[&](int level,bool muted=false) {
        const std::array<facet::Value,2> args{level,muted};
        const auto scene=build("Volume",args);
        return *sole(scene).rgba;
    };
    const auto play=icon("play","",1), pause=icon("pause","",1);
    const auto mid=icon("pause","play",.5f);
    check(*sole(play).rgba!=*sole(mid).rgba && *sole(pause).rgba!=*sole(mid).rgba,
          "a public transition must render the native intermediate shape");
    const auto& r=mid.rectangles.at(sole(mid).carrier);
    check(r.x==4 && r.y==5 && r.color==JES::theme.fontDark,"position and Spectralium color");
    const auto unknown=icon("not-a-public-icon","",1), app=icon("app","",1);
    check(*sole(unknown).rgba==*sole(app).rgba,"unknown glyph should fall back to app");
    for(const auto& item:JES::dycon::catalog) {
        const std::string name(item.name);
        const std::array<facet::Value,1> args{name};
        const auto preview=build("Preview",args);
        check(preview.rasters.size()==1,"preview must draw exactly one icon");
        const auto& ink=preview.rectangles.at(preview.rasters.front().carrier);
        check(ink.x==33 && ink.y==9,"gallery icon must be centered horizontally and offset vertically");
        check(preview.interactions.size()==(!item.partner.empty() || JES::dycon::catalog_self_preview(item.glyph)?1u:0u),
              "only authored pairs and effects should capture hover and click");
        check(*preview.rasters.front().rgba==*icon(name.c_str(),"",1).rasters.front().rgba,
              "preview and native icon must start at the same endpoint");
    }
    const std::array<facet::Value,1> send_name{"send"};
    const auto preview_send=[&]{return build("Preview",send_name);};
    const auto phase=[&](const vw::Scene& scene){return *sole(scene).rgba;};
    auto send_preview=preview_send();
    send_preview.interactions.front().on_hover(true);
    preview_send(); // Start the hover tween.
    std::this_thread::sleep_for(std::chrono::milliseconds(240));
    check(phase(preview_send())==phase(icon("stop","send",.5f)),
          "hover must render the actual halfway morph");
    send_preview.interactions.front().on_click({.button=vw::mouse::left});
    preview_send(); // Start the click tween while still hovered.
    std::this_thread::sleep_for(std::chrono::milliseconds(240));
    check(phase(preview_send())==phase(icon("stop","",1)),"click must switch to the partner");
    send_preview.interactions.front().on_hover(false);
    check(phase(preview_send())==phase(icon("stop","",1)),"the partner must remain on leave");
    const std::array<facet::Value,1> link_name{"external-link"}, link_motion{1.f};
    const auto preview_link=[&]{return build("Preview",link_name);};
    const auto link_rest=phase(preview_link()), link_out=phase(build("Link",link_motion));
    check(link_rest!=link_out,"external-link effect must change the raster through D.Icon");
    auto link_preview=preview_link();
    const auto& link_input=link_preview.interactions.front();
    link_input.on_hover(true);
    preview_link();
    std::this_thread::sleep_for(std::chrono::milliseconds(155));
    check(phase(preview_link())==link_out,"hover extends the external-link arrow");
    link_input.on_click({.button=vw::mouse::left});
    preview_link();
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    check(phase(preview_link())!=link_out,"click replays the motion while hovered");
    link_input.on_hover(false);
    preview_link();
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    check(phase(preview_link())==link_rest,"replay settles at rest after leaving");
    const auto clock=icon("clock","",1,"09:40"), later=icon("clock","",1,"09:45");
    check(*sole(clock).rgba!=*sole(later).rgba,"caller time should set the clock hands");
    JES::theme.animations=0;
    link_input.on_hover(true);
    link_input.on_click({.button=vw::mouse::left});
    check(phase(preview_link())==link_rest && phase(build("Link",link_motion))==link_rest,
          "reduced motion disables external-link animation");
    const auto reduced=icon("pause","play",.5f);
    check(*sole(reduced).rgba==*sole(pause).rgba,"reduced motion should show the destination pose");
    check(volume(0)==volume(25) && volume(25)!=volume(26) && volume(50)!=volume(51) &&
          volume(75)!=volume(76) && volume(0)!=volume(0,true),"public volume bands and mute");
    check(volume(100)==volume(150),"amplified volume stays in the three-wave band");

    auto pattern=(fs::temp_directory_path()/"jes-dycon-plugin.XXXXXX").string();
    check(mkdtemp(pattern.data())!=nullptr,"temporary plugin root");
    const fs::path root=pattern, dir=root/"dycon-preview";
    struct Cleanup {fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
    fs::create_directory(dir);
    fs::copy_file(fs::path(argv[1])/"center.plugin.json",dir/"center.plugin.json");
    auto fixture=JES::CenterPlugins::read(fs::path(argv[1])/"entry.facet",64*1024);
    fixture.insert(fixture.find("    S.Text("),R"(
    if projectId == "Just Enough Shell" {
      D.Icon(name: "app", size: 22, place: { x: pad, y: pad + 20 })
    }
)");
    std::ofstream(dir/"entry.facet")<<fixture;
    JES::JwindowAddons::Worker native;
    native.config={{"projectId","not the host"}};
    const auto request=native.make_job("","");
    check(request.at("projectId")=="Just Enough Shell" &&
          request.at("settings").at("projectId")=="not the host",
          "native request must keep host identity separate from user settings");
    JES::plugin_config.entries["dycon-preview"]={.active=true};
    JES::CenterPlugins center; center.root=root;
    const auto tiles=center.scan();
    check(tiles.size()==1,"example doesn't load in real Plugin Center loader");
    vw::Scene first;vw::Ui ui(first);
    JES::CenterPlugins::build(tiles[0],ui,230,70,6,4,14);
    const auto host_icon=[](const vw::Raster& r){ return r.use_tint && r.width==44 && r.height==44; };
    check(std::count_if(first.rasters.begin(),first.rasters.end(),host_icon)==1,
          "Plugin Center must expose the host projectId");
    std::ofstream(dir/"addon.plugin.json")<<R"({"api":1,"api_version":"1.0.0","enabled":true,"jwindow":{"title":"Dycon","source":"entry.facet","view":"Panel"},"settings":{"preview_volume":62},"required_settings":["preview_volume"]})";
    JES::JwindowAddons window; window.root=root; window.refresh();
    check(window.find("dycon-preview")==2,"Jwindow did not load the same Facet view");
    vw::Scene second;vw::Ui w(second);
    window.draw(w,2,20,20,550,350,6,4,14);
    check(std::count_if(second.rasters.begin(),second.rasters.end(),host_icon)==1,
          "Facet Jwindow must expose the host projectId");
    std::cout<<"DYCON_PLUGIN_CENTER_JWINDOW_NAMES_TINT_MORPH_MOTION_VOLUME_PASS\n";
}
