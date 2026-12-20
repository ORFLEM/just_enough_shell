#include "bar/presentation.hpp"
#include "app/actions.hpp"
#include "bar/hbar.facet.hpp"
#include "jes_lib/rounded_geometry.hpp"
#include <sys/eventfd.h>
#include <unistd.h>

namespace JES::app {

using JES::bar_relocation::Edge;

double bar_frame_interval(const AppConfig& cfg, const vw::Output& output) {
    const double hz = cfg.vsync && output.refresh > 0
        ? output.refresh / 1000.0 : cfg.vsync ? 60. : cfg.tickrate;
    return 1. / std::clamp(hz, 1., 60.);
}

bool BarPresentation::side_bar() const { return JES::bar_relocation::side(bar_relocation.active()); }
bool BarPresentation::right_bar() const { return bar_relocation.active()==Edge::right; }
bool BarPresentation::popup_visible() const { return !bar_relocation.running(); }
std::uint32_t BarPresentation::bar_edge() const {
        return JES::theme.barOnTop ? vw::anchor::top : vw::anchor::bottom;
}
std::uint32_t BarPresentation::side_anchor() const {
        return right_bar()?vw::anchor::right:vw::anchor::left;
}
vw::Margin BarPresentation::side_margin(int top,int bottom,int aside) const {
        return vw::Margin{top,right_bar()?aside:0,bottom,right_bar()?0:aside};
}
float BarPresentation::side_clearance(float width,float progress) const {
        return std::lerp(-width,std::max(0.f,JES::theme.wtw),std::clamp(progress,0.f,1.f));
}
float BarPresentation::side_slide(float width,float progress) const {
        const float clearance=side_clearance(width,progress);
        return right_bar()?std::max(0.f,JES::theme.wtw)-clearance:clearance;
}
float BarPresentation::side_radius(float width,float progress) const {
        const float gap=std::max(0.f,JES::theme.wtw);
        // Keep the normal radius at rest, including when wtw is zero.
        return gap>0.f?JES::spectralium::slideRadius(JES::theme.rad(0),side_clearance(width,progress),gap)
                      :(progress>=1.f?JES::theme.rad(0):0.f);
}
void BarPresentation::popup_input(std::vector<std::array<std::int32_t,4>>& regions,
                                float x,float y,float w,float h,float sw,float sh) {
        const int x0=int(std::max(0.f,std::floor(x))),y0=int(std::max(0.f,std::floor(y)));
        const int x1=int(std::min(sw,std::ceil(x+w))),y1=int(std::min(sh,std::ceil(y+h)));
        if(x1>x0&&y1>y0)regions.push_back({x0,y0,x1-x0,y1-y0});
}



float BarPresentation::rail_cut_target() const {
        return JES::rounded_geometry::screen_cut(JES::theme.mainRad,JES::theme.panelHeight(),
            JES::theme.wtw,current_cfg.disable_corners,current_cfg.minibar);
}
int BarPresentation::popup_side_margin(std::string key,const vw::Output& output,
                                       float extent,JES::vertical_bar::Dock dock) const {
        const float gap = std::max(0.f,JES::theme.wtw), screen=float(output.height);
        float rail=JES::adaptive_bar::bar_width(screen,gap,
            current_cfg.minibar?current_cfg.minibarSize:0.f,rail_cut_target());
        if(painted_bar_output==output.name)rail=std::max(rail,painted_rail_length);
        const float first=dock==JES::vertical_bar::Dock::top?gap:
            dock==JES::vertical_bar::Dock::bottom?screen-gap-extent:(screen-extent)*.5f;
        const float target=JES::vertical_bar::popup_side_offset(
            screen,rail,first,extent,gap,JES::theme.panelHeight());
        return int(std::lround(vw::animate("jes.side-popup."+key+"."+output.name,
            std::max(0.f,target-gap),{.duration=.14*JES::theme.animations,.easing=vw::Easing::out_cubic})));
}

int BarPresentation::popup_dock_margin(std::string key, const vw::Output& output,
                                       float popup_width, float internal_gap,float clearance) const {
        const auto& theme = JES::theme;
        const float gap = std::max(0.f, theme.wtw);
        const float screen = float(output.width);
        float bar_width = JES::adaptive_bar::bar_width(screen,gap,
            current_cfg.minibar ? current_cfg.minibarSize : 0.f,rail_cut_target());
        if (painted_bar_output == output.name)
            bar_width = std::max(bar_width,painted_bar_width);
        const float target = JES::adaptive_bar::popup_edge_offset(
            screen,bar_width,popup_width,gap,theme.panelHeight());
        return int(std::lround(vw::animate("jes.popup-dock."+key+"."+output.name,
            std::max(0.f,target-internal_gap)+(target>gap?clearance:0.f),
            {.duration=.14*theme.animations,.easing=vw::Easing::out_cubic})));
}
vw::Clip BarPresentation::lower_left_bounds(const vw::Output& output,float sw,float bottom,
                                       float extent,std::string key,bool avoid_side) const {
        const auto side=avoid_side&&side_bar();
        const int edge=side?popup_side_margin(std::move(key),output,extent,JES::vertical_bar::Dock::bottom):0;
        const float left=side&&!right_bar()?float(edge):0.f;
        const float right=side&&right_bar()?float(edge):0.f;
        return vw::Clip{.x=left,.y=0.f,.width=std::max(0.f,sw-left-right),.height=bottom};
}

bool BarPresentation::update_spectrum(const AppState& state) {
    auto spectrum = current_cfg.disableCava ? nullptr : state.cava_data.bars.load();
    if (spectrum == last_spectrum) return false;
    last_spectrum = std::move(spectrum);
    const auto now = SteadyClock::now();
    const bool started = now >= cava_active_until;
    cava_active_until = now + JES::cava_activity_window;
    return started;
}

void BarPresentation::mount(vw::App& app, AppActions& actions, AppState& state,
                            const std::function<UiSnapshot()>& make_snapshot) {
    bar_carousel.reload();
    const int corner_update_fd = eventfd(0,EFD_NONBLOCK|EFD_CLOEXEC);
    wall_corner.update_fd = player_corner.update_fd = panel_corner.update_fd =
        map_corner.update_fd = jwindow_corner.update_fd = corner_update_fd;
    app.on_event(corner_update_fd,[corner_update_fd]{
        std::uint64_t count=0;
        return read(corner_update_fd,&count,sizeof(count))==sizeof(count);
    });
    // The edges have distinct Wayland surfaces: an incoming rail can be
    // configured offscreen while the outgoing rail keeps its original anchor.
    for(const auto edge : {Edge::top,Edge::bottom,Edge::left,Edge::right})
    app.surface([&,edge](vw::Ui& ui) {
        const auto rail=bar_relocation.rail(edge,SteadyClock::now());
        if(!popup_visible())bar_carousel.close_popup();
        if(!rail.present) return;
        const bool active=edge==bar_relocation.active();
        const bool side=JES::bar_relocation::side(edge), right=edge==Edge::right;
        const bool top=edge==Edge::top;
        const float hidden=rail.hidden*std::ceil(JES::theme.panelHeight()+std::max(0.f,JES::theme.wtw));
        std::optional<std::vector<std::array<std::int32_t,4>>> input;
        if(!popup_visible()) input.emplace();
        const float thickness=JES::theme.panelHeight();
        const auto output=vw::current_output();
        const float span=side?float(output.height):float(output.width);
        const float requested_cut=JES::spectralium::barExtent(
            "rail.corner-cut."+std::to_string(static_cast<int>(edge)),rail_cut_target());
        const float gap=std::max(0.f,JES::theme.wtw);
        const float cut=std::clamp(requested_cut,0.f,std::max(0.f,span-2*gap-1.f));
        const float length=JES::adaptive_bar::bar_width(span,gap,
            current_cfg.minibar?current_cfg.minibarSize:0.f,cut);
        struct RestoreRailTheme {
            bool top=JES::theme.barOnTop;
            float radius=JES::theme.mainRad;
            ~RestoreRailTheme() { JES::theme.barOnTop=top; JES::theme.mainRad=radius; }
        } restore;
        JES::theme.barOnTop=top;
        JES::theme.mainRad=JES::rounded_geometry::fit_radius(restore.radius,thickness,length);
        // Keep the square parent bounds without overwriting rounded child masks.
        const auto clip_rail = [&](const vw::Widget& bar) {
            const auto& b=ui.scene().rectangles[bar.begin];
            ui.clip(bar,{.x=b.x,.y=b.y,.width=b.width,.height=b.height});
        };
        JES::spectralium::ButtonFrame frame(rail_buttons[static_cast<std::size_t>(edge)]);
        update_spectrum(state);
        UiSnapshot snapshot = make_snapshot();
        snapshot.active_window_name=snapshot.bar.activeWindow;
        // Older adapters put the application ID in active_window.
        const auto& app_id = snapshot.bar.activeAppId.empty()
            ? snapshot.bar.activeWindow : snapshot.bar.activeAppId;
        if(!app_id.empty() && actions.launcher) {
            const auto& outline=actions.launcher->app_outline(app_id);
            if(!outline.name.empty()) snapshot.active_window_name=outline.name;
            else if(snapshot.active_window_name.empty()) snapshot.active_window_name=app_id;
            snapshot.active_window_icon=outline.path;
        }
        const auto now=SteadyClock::now();
        const float wall_pulse=wall_corner.sample(now);
        const float player_pulse=player_corner.sample(now);
        const float panel_pulse=panel_corner.sample(now);
        bar_carousel.begin_anchors();
        JES::adaptive_bar::PluginButtonFrame plugin_buttons(bar_carousel);
        using PopupEdge=JES::plugin_popup::Edge;
        JES::bar_window::Frame window_frame(window_hover,output.name,
            side?(right?PopupEdge::right:PopupEdge::left):(top?PopupEdge::top:PopupEdge::bottom),
            active&&popup_visible());
        if(side){
            auto bar=JES::vertical_bar::draw(ui,snapshot,actions,bar_carousel,right,
                current_cfg.minibar?current_cfg.minibarSize:0.f,cut);
            if(active) {
                painted_bar_output=vw::current_output().name;
                painted_rail_length=bar.height;
                painted_bar_width=0.f;
            }
            auto& background=ui.scene().rectangles[bar.begin];
            // Rotate the hbar's signed-distance corners to the inward edge.
            // A short rail has no corner seam with a screen-corner popup.
            const float screen=float(vw::current_output().height);
            if(!current_cfg.minibar||screen<=0.f||bar.height>=screen-2*JES::theme.wtw-1.f){
                background.corner_radii[right?0:1]=background.radius*(1.f-wall_pulse);
                background.corner_radii[right?3:2]=background.radius*
                    (1.f-std::max(player_pulse,panel_pulse));
            }
            clip_rail(bar);
            ui.move(bar,right?hidden:-hidden,0.f);
            if(active)bar_carousel.update_anchors(ui,output.name,
                right?float(output.width)-int(thickness+gap):0.f,0.f,popup_visible(),
                bar.begin,right?JES::plugin_popup::Edge::right:JES::plugin_popup::Edge::left);
            ui.surface({.width=JES::theme.panelHeight()+JES::theme.wtw,.height=0,
                .anchor=(right?vw::anchor::right:vw::anchor::left)|vw::anchor::top|vw::anchor::bottom,.layer=vw::Layer::top,
                .exclusive_zone=-1,.surface_namespace=right?"jes-vbar-right":"jes-vbar-left",
                .input_regions=std::move(input),.refresh_interval=!current_cfg.disableCava && SteadyClock::now()<cava_active_until
                    ? bar_frame_interval(current_cfg,vw::current_output()):1.});
            return;
        }
        if(active) painted_rail_length=0.f;

        // A regular hbar is the original bar.facet. The compact layout
        // remains opt-in via minibar, where the original rows would not fit.
        const float bar_x=gap+cut*.5f;
        const float end_pad=JES::rounded_geometry::end_inset(JES::theme.mainRad,JES::theme.margins);
        const float ink_guard=JES::rounded_geometry::content_guard(JES::theme.rad(1.f),
            thickness-2*JES::theme.margins,std::max(18.f,JES::theme.fontSize*1.12f));
        auto& settings_spin=settings_spins[top?0:1];
        const auto bar = current_cfg.minibar
            ? JES::adaptive_bar::draw(ui,snapshot,actions,bar_carousel,settings_spin,current_cfg.minibarSize)
            : views::BaseBar(ui,snapshot,actions,bar_carousel,length,bar_x,end_pad,ink_guard,settings_spin);
        auto& background = ui.scene().rectangles[bar.begin];
        if(active) {
            painted_bar_output = vw::current_output().name;
            painted_bar_width = background.width;
        }
        const float radius = background.radius;
        const int left_index = JES::theme.barOnTop ? 3 : 0;
        const int right_index = JES::theme.barOnTop ? 2 : 1;
        const bool bottom=!JES::theme.barOnTop;
        const float map_pulse=bottom?map_corner.sample(now):0.f;
        const float jwindow_pulse=bottom?jwindow_corner.sample(now):0.f;
        const float bar_first=(float(output.width)-background.width)*.5f;
        const float map_height=std::min(300.f,std::max(1.f,float(output.height)-JES::theme.panelHeight()-3*JES::theme.wtw));
        const float map_width=actions.minimap.full?float(output.width):map_height*float(output.width)/
            std::max(1.f,float(output.height));
        const bool map_at_corner=!current_cfg.minibar||map_width+JES::theme.wtw>bar_first;
        const bool jw_at_corner=!current_cfg.minibar; // short centered rail has no lower-left seam
        background.corner_radii[left_index] = radius * (1.f - std::max({wall_pulse,
            map_at_corner?map_pulse:0.f,jw_at_corner?jwindow_pulse:0.f}));
        background.corner_radii[right_index] = radius * (1.f - std::max(player_pulse,panel_pulse));

        clip_rail(bar);
        ui.move(bar,0.f,top?-hidden:hidden);
        if(active)bar_carousel.update_anchors(ui,output.name,0.f,
            top?0.f:float(output.height)-int(thickness+gap),popup_visible(),
            bar.begin,top?JES::plugin_popup::Edge::top:JES::plugin_popup::Edge::bottom);
        ui.surface({
            .width = 0,
            .height = static_cast<std::int32_t>(JES::theme.panelHeight() + JES::theme.wtw),
            .anchor = bar_edge() | vw::anchor::left | vw::anchor::right,
            .layer = vw::Layer::top,
            .exclusive_zone = -1,
            .surface_namespace = top?"jes-bar-top":"jes-bar-bottom",
            .input_regions = std::move(input),
            .refresh_interval = !current_cfg.disableCava && SteadyClock::now() < cava_active_until ? bar_frame_interval(current_cfg, vw::current_output()) : 1.
        });
    });

    // This is a separate, input-shaped surface, not a Jwindow tab.
    app.surface([this](vw::Ui& ui) {
        constexpr auto slide="jes.plugin-popup.slide";
        const auto clear = [&] {
            if(painted_plugin_popup) vw::animate(slide,0,{.duration=0});
            painted_plugin_popup.reset();
            painted_popup_output.clear();
            plugin_popup_buttons.clear();
        };
        if(!popup_visible()){clear();return;}
        const auto output_name=bar_carousel.popup_output();
        auto live=bar_carousel.popup(output_name);
        const bool open=live.has_value();
        if(open) {
            if(painted_plugin_popup &&
               (painted_plugin_popup->uid!=live->uid || painted_popup_output!=output_name))clear();
            painted_popup_output=output_name;
            painted_plugin_popup=std::move(live);
        } else if(!output_name.empty() || !bar_carousel.popup_closing()) {
            // Invalidated anchors and revoked plugins must disappear immediately.
            clear();
            return;
        }
        if(!painted_plugin_popup)return;
        const auto outputs=vw::outputs();
        const auto output_at=std::ranges::find(outputs,painted_popup_output,&vw::Output::name);
        if(output_at==outputs.end()){clear();return;}
        const auto& output=*output_at;
        const auto& card=*painted_plugin_popup;
        const float progress=static_cast<float>(vw::animate(slide,open?1.:0.,{
            .duration=(open?.22:.18)*JES::theme.animations,.initial=0.,
            .easing=open?vw::Easing::out_cubic:vw::Easing::in_out_cubic,.min=0.,.max=1.
        }));
        if(!open&&progress<=0.f){clear();return;}
        using P=JES::plugin_popup::Edge;
        const auto edge=bar_relocation.active();
        const auto placement=edge==Edge::top?P::top:edge==Edge::bottom?P::bottom:edge==Edge::left?P::left:P::right;
        const float gap=std::max(0.f,JES::theme.wtw);
        const float pad=std::clamp(JES::theme.margins*2.f,8.f,16.f);
        const float font=std::clamp(JES::theme.fontSize,12.f,20.f);
        const float line=std::ceil(font*1.35f), header=line+std::clamp(gap,2.f,24.f);
        const float row_gap=std::clamp(JES::theme.spacing,1.f,4.f);
        const float row_h=std::max(24.f,line+4);
        const auto& content=card.card;
        const float avail_w=float(output.width)-(JES::bar_relocation::side(edge)?JES::theme.panelHeight()+gap:0.f);
        const float avail_h=float(output.height)-(JES::bar_relocation::side(edge)?0.f:JES::theme.panelHeight()+gap);
        if(avail_w<100.f+2*gap||avail_h<2*pad+header+2*gap){clear();return;}
        const auto legacy_width=std::floor(std::min(300.f,avail_w-2*gap));
        const float budget=avail_h-2*gap-2*pad-header;
        const auto rows=std::min(content.items.size(),std::size_t(budget/(row_h+row_gap)));
        const auto count=std::min(content.lines.size(),
            std::size_t(std::max(0.f,budget-(row_h+row_gap)*rows)/line));
        const auto legacy_height=std::ceil(2*pad+header+line*count+(row_h+row_gap)*rows);
        const auto viewport=card.sandbox?JES::plugin_popup::facet_viewport(card.anchor,placement,
            float(output.width),float(output.height),gap,card.sandbox->spec):std::nullopt;
        if(card.sandbox && (!viewport||viewport->w<2*pad+line+1||viewport->h<2*pad+header+1)) {
            clear();return;
        }
        const float width=viewport?viewport->w:legacy_width;
        const float height=viewport?viewport->h:legacy_height;
        const auto target=JES::plugin_popup::place(card.anchor,placement,float(output.width),
            float(output.height),width,height,gap);
        if(!target){clear();return;}
        const int x=int(std::lround(target->x)),y=int(std::lround(target->y));
        const auto radius=JES::rounded_geometry::fit_radius(JES::theme.rad(0),width,height);
        const auto begin=ui.scene().rectangles.size();
        ui.rectangle({.width=width,.height=height,.radius=radius,.color=JES::theme.bg1});
        namespace S=JES::spectralium;
        const auto ink=[&](const std::string& value,float at,float cap,const char* tone) {
            S::Text(ui,{.text=value,.place={.x=pad,.y=at,.clip=vw::Clip{pad,at,cap,line,0}},
                       .color=tone,.size=font,.max_width=cap,.max_lines=1});
        };
        S::ButtonFrame frame(plugin_popup_buttons);
        if(card.sandbox) {
            const auto& session=card.sandbox->session;
            ink(card.sandbox->spec.title,pad,width-2*pad-line,"accent");
            const float inner_w=width-2*pad,inner_h=height-2*pad-header;
            if(open)session->resize({inner_w,inner_h,0.f,row_gap,font});
            const auto message=[&](const std::string& msg) {
                S::Text(ui,{.text=msg,.place={.x=pad,.y=pad+header,
                    .clip=vw::Clip{pad,pad+header,inner_w,inner_h,0}},
                    .size=font,.max_width=inner_w,.max_lines=3});
            };
            if(!session->failure.empty()||session->generation==0) {
                message(session->failure.empty()?"Loading plugin…":session->failure);
            } else {
                try {
                    vw::Scene scratch;
                    scratch.width=inner_w;scratch.height=inner_h;
                    vw::Ui inner(scratch);
                    mvp_facet::Dispatch dispatch;
                    if(open&&card.interactive) {
                        dispatch=[this,uid=card.uid,revision=card.revision,
                                  generation=session->generation](nlohmann::json event) {
                            if(popup_visible())bar_carousel.facet_popup_action(uid,revision,generation,std::move(event));
                        };
                    }
                    const auto result=card.sandbox->replay->render(inner,session->nodes,inner_w,inner_h,dispatch);
                    JES::CenterPlugins::check(scratch,result);
                    sandbox_popup_renderer.insert(ui,scratch,pad,pad+header,inner_w,inner_h);
                } catch(...) {
                    session->block("Invalid plugin UI scene");
                    message(session->failure);
                }
            }
        } else {
            ink(content.title,pad,width-2*pad-line,"accent");
            for(std::size_t row=0;row<count;++row)
                ink(content.lines[row],pad+header+line*row,width-2*pad,"font");
            for(std::size_t row=0;row<rows;++row) {
                const auto& item=content.items[row];
                const float ypos=pad+header+line*count+(row_h+row_gap)*row+row_gap;
                const float row_width=width-2*pad;
                using Action=JES::plugin_popup::Action;
                const auto dispatch=[this,uid=card.uid,revision=card.revision,id=item.id](Action action,int delta=0) {
                    if(popup_visible())bar_carousel.popup_action(uid,revision,id,action,delta);
                };
                const auto can=[&](Action action){return open&&card.interactive&&item.allows(action);};
                S::ButtonProps props{
                    .id="plugin-popup/"+card.uid+"/"+item.id,.color="bg2",
                    .place={.x=pad,.y=ypos},.depth=1,.width=row_width,.height=row_h,
                    .hover_style=open&&card.interactive&&item.actions!=0};
                if(can(Action::click)) props.on_click=[dispatch]{dispatch(Action::click);};
                if(can(Action::right_click)) props.on_right_click=[dispatch]{dispatch(Action::right_click);};
                if(can(Action::middle_click)) props.on_middle_click=[dispatch]{dispatch(Action::middle_click);};
                if(can(Action::scroll)) props.on_scroll=[dispatch](const vw::ScrollEvent& e){
                    if(!std::isfinite(e.delta)||e.delta==0)return;
                    const int amount=static_cast<int>(std::lround(std::clamp(double(e.delta),-1200.,1200.)));
                    dispatch(Action::scroll,amount!=0?amount:(e.delta>0?1:-1));
                };
                const facet::Children label([&](vw::Ui& local) {
                    std::vector<vw::Widget> out;
                    const float art=std::min(16.f,row_h-4.f);
                    float left=6.f;
                    constexpr auto start=vw::anchor::left|vw::anchor::top;
                    if(item.bitmap) {
                        out.push_back(JES::plugin_popup_icon::paint(local,*item.bitmap,art,{.x=left,.y=(row_h-art)*.5f,.anchor=start}));
                        left+=art+5;
                    } else if(!item.icon.empty()) {
                        out.push_back(S::Text(local,{.text=item.icon,.place={.x=left,.y=(row_h-line)*.5f,.anchor=start},
                            .color="accent",.size=font,.icon_font=true,.width=art,.max_width=art,.max_lines=1,.align="center"}));
                        left+=art+5;
                    }
                    const float text_width=std::max(1.f,row_width-left-6.f);
                    out.push_back(S::Text(local,{.text=item.label,.place={.x=left,.y=(row_h-line)*.5f,.anchor=start,
                        .clip=vw::Clip{left,0,text_width,row_h,0}},.color="font",.size=font,
                        .max_width=text_width,.max_lines=1}));
                    return out;
                },ui);
                S::Button(ui,props,label);
            }
        }
        const facet::Children empty([](vw::Ui&){return std::vector<vw::Widget>{};},ui);
        S::ButtonProps close{.id="plugin-popup.close",.label="×",.variant="transparent",
                      .place={.x=width-pad-line,.y=pad},.width=line,.height=line};
        if(open) {
            close.on_click=[this]{bar_carousel.close_popup(true);};
            ui.keyboard([this](const vw::KeyEvent& key) {
                if(key.name!="Escape")return false;
                bar_carousel.close_popup(true);
                return true;
            },vw::Keyboard::on_demand);
        }
        S::Button(ui,close,empty);
        // The fixed viewport begins at the rail's inner edge, not at
        // the resting card. The card crosses wtw as part of the slide.
        const bool side=placement==P::left||placement==P::right;
        const bool from_start=placement==P::left||placement==P::top;
        const int rail_edge=static_cast<int>(std::lround(side
            ? card.anchor.x+(from_start?card.anchor.w:0.f)
            : card.anchor.y+(from_start?card.anchor.h:0.f)));
        const int resting_edge=side?x+(from_start?0:int(width)):y+(from_start?0:int(height));
        const int inset=std::max(0,from_start?resting_edge-rail_edge:rail_edge-resting_edge);
        const int surface_x=x-(side&&from_start?inset:0);
        const int surface_y=y-(!side&&from_start?inset:0);
        const float surface_w=width+(side?inset:0), surface_h=height+(side?0:inset);
        const float slide_offset=(from_start?-1.f:1.f)*(side?surface_w:surface_h)*(1.f-progress);
        const float offset=slide_offset+(from_start?inset:0);
        const float dx=side?offset:0.f, dy=side?0.f:offset;
        const vw::Widget group{begin,ui.scene().rectangles.size(),width,height};
        if(dx!=0.f||dy!=0.f)ui.move(group,dx,dy);
        ui.clip(group,{.x=0,.y=0,.width=surface_w,.height=surface_h});
        // Only the visible card can capture input, never the gap or close animation.
        std::vector<std::array<std::int32_t,4>> input;
        if(open&&progress>0.f)popup_input(input,dx,dy,width,height,surface_w,surface_h);
        ui.surface({.width=int(surface_w),.height=int(surface_h),.anchor=vw::anchor::top|vw::anchor::left,
                    .layer=vw::Layer::top,.margin={surface_y,0,0,surface_x},.exclusive_zone=-1,
                    .surface_namespace="jes-plugin-popup",.output=output.name,
                    .input_regions=std::move(input)});
    });

    // Отдельная Surface для резервирования места под панель
    app.surface([&](vw::Ui& ui) {
        ui.rectangle({
            .width = 1,
            .height = 1,
            .color = vw::rgba(0)
        });

        ui.surface({
            .width = side_bar()?1.f:0.f,
            .height = side_bar()?0.f:1.f,
            .anchor = side_bar()?side_anchor()|vw::anchor::top|vw::anchor::bottom:bar_edge(),
            .layer = vw::Layer::top,
            .exclusive_zone = static_cast<std::int32_t>(
                JES::theme.panelHeight() + JES::theme.wtw
            ),
            .surface_namespace = "jes-bar-reserve",
            .input_regions = std::vector<std::array<std::int32_t, 4>>{}
        });
    });
}

} // namespace JES::app
