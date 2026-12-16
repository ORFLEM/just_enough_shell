#pragma once
#include "model.hpp"
#include "jes_lib/jes_components.hpp"
#include "jes_lib/jes_image.hpp"
#include "dycon/widget.hpp"
#include <format>

namespace JES {
inline vw::Widget MiniMapPanel(vw::Ui& ui,MiniMap& model,float w,float h,bool interactive) {
    using namespace spectralium;
    const auto alpha=[](vw::Color c,float a){c[3]*=a;return c;};
    const float p=std::max(3.f,theme.margins), g=std::max(3.f,theme.spacing);
    const float font=theme.fontSize, btn_h=std::max(22.f,font+2*p+2);
    RectangleProps bg;
    bg.width=w; bg.height=h; bg.color="bg1"; bg.opacity=.85f; bg.radius=theme.rad(0);
    bg.place={.x=0,.y=0};
    auto frame=Rectangle(ui,bg);
    const auto small_box=[&](float x,float y,float width,float height,vw::Color fill,float radius=0.f) {
        return ui.rectangle({.width=std::max(1.f,width),.height=std::max(1.f,height),.radius=radius,
            .color=fill,.place={.x=x,.y=y}});
    };
    const auto label=[&](std::string s,float x,float y,float width,float size=0.f,bool bold=false) {
        return Text(ui,{.text=std::move(s),.place={.x=x,.y=y},.size=size>0?size:font,.bold=bold,
            .width=std::max(1.f,width),.max_lines=1});
    };
    const facet::Children no_children([](vw::Ui&){return std::vector<vw::Widget>{};},ui);
    const auto button=[&](std::string id,std::string name,float x,float y,float width,std::function<void()> click,bool selected=false,bool sidebar=false) {
        ButtonProps bp; bp.id="minimap."+id; bp.label=std::move(name); bp.width=std::max(1.f,width);
        bp.height=btn_h; bp.depth=1.f; bp.place={.x=x,.y=y}; bp.variant=selected?"ibasic":"basic";
        if (sidebar && !selected) bp.color="bg1";
        if (interactive) bp.on_click=std::move(click);
        return Button(ui,bp,no_children);
    };
    const auto hit=[&](float x,float y,float width,float height,std::function<void()> select={}) {
        vw::Input in;
        if (interactive) {
            if (select) in.on_click=[op=std::move(select)](const vw::ClickEvent& e){if (e.left()) op();};
            in.on_middle_click=[&model](const vw::ClickEvent&){model.expand();};
            in.drag_button=vw::mouse::right;
            in.on_drag_start=[&model](const vw::DragEvent&){model.drag_start();};
            in.on_drag=[&model](const vw::DragEvent& e){model.drag(e);};
            in.on_drag_end=[&model](const vw::DragEvent& e){model.drag_end(e);};
            in.on_scroll=[&model](const vw::ScrollEvent& e){model.zoom(e.delta);};
        }
        return ui.rectangle({.width=width,.height=height,.color={0,0,0,0},.place={.x=x,.y=y},.input=std::move(in)});
    };
    const float side=model.full && w>470.f ? std::min(200.f,w*.31f):0.f;
    const float cw=std::max(1.f,w-2*p-(side>0?side+g:0.f)), ch=std::max(1.f,h-2*p);
    const float cx=p+cw*.5f,cy=p+ch*.5f;
    const double ratio=model.ratio();
    const auto project=[&](MiniMap::Point pos) {
        return std::array<float,2>{cx+static_cast<float>((pos.x-model.center.x)*ratio),
            cy-static_cast<float>((pos.y-model.center.y)*ratio)};
    };
    auto map=hit(p,p,cw,ch);
    if (model.valid_camera) {
        const auto c=project(model.camera);
        const auto o=vw::current_output();
        const auto z=std::max(.02,model.camera_zoom);
        const float vw=static_cast<float>(o.width*ratio/z), vh=static_cast<float>(o.height*ratio/z);
        if (vw>=5.f && vh>=5.f) {
            const auto ink=alpha(theme.accent,.35f);
            small_box(c[0]-vw/2,c[1]-vh/2,vw,1,ink); small_box(c[0]-vw/2,c[1]+vh/2,vw,1,ink);
            small_box(c[0]-vw/2,c[1]-vh/2,1,vh,ink); small_box(c[0]+vw/2,c[1]-vh/2,1,vh,ink);
        }
    }
    for (const auto& win:model.windows) {
        const auto c=project(win.center);
        const float ww=std::max(5.f,static_cast<float>(win.size.x*ratio));
        const float wh=std::max(5.f,static_cast<float>(win.size.y*ratio));
        const float x=c[0]-ww/2,y=c[1]-wh/2;
        if (x>=p+cw || x+ww<=p || y>=p+ch || y+wh<=p) continue;
        const float r=std::clamp(theme.mainRad*static_cast<float>(ratio)*10.f,1.f,10.f);
        small_box(x,y,ww,wh,win.focused?alpha(theme.accent,.78f):alpha(theme.bg2,.88f),r);
        if (win.focused && ww>5 && wh>5) small_box(x+2,y+2,ww-4,wh-4,theme.bg1,std::max(1.f,r-1));
        const float icon=std::min({23.f,ww-6,wh-6});
        if (icon>=10&&!win.app.empty()&&win.app.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-")==std::string::npos) {
            try {
                const auto* app=model.outline_icons ? &model.app_icon(win.app) : nullptr;
                if (app && !app->outline.empty()) {
                    Image(ui,{.path=app->outline,.width=icon,.height=icon,.radius=0,
                        .fit="contain",.tint_role="accent",.place={.x=x+3,.y=y+3}});
                    const float text_size=std::max(8.f,font*.8f), text_width=ww-icon-11.f;
                    const auto glyphs=std::ranges::count_if(app->name,[](unsigned char c){return (c&0xc0)!=0x80;});
                    if (text_width>=std::max(22.f,glyphs*text_size*.67f) && wh>=text_size+7.f)
                        label(app->name,x+icon+7,y+3+std::max(0.f,(icon-text_size)*.5f),text_width,text_size);
                } else {
                    ui.image({.icon=win.app,.width=icon,.height=icon,.fit=vw::ImageFit::contain,.place={.x=x+3,.y=y+3}});
                }
            } catch (...) {
                if (ww>36.f) label(win.app,x+3,y+3,ww-6,std::max(8.f,font*.8f));
            }
        }
        hit(x,y,ww,wh,[&model,id=win.id]{model.focus(id);});
    }
    for (const auto& mark:model.waypoints) {
        const auto xy=project(mark.position);
        if (xy[0]<p || xy[0]>p+cw || xy[1]<p || xy[1]>p+ch) continue;
        const float ww=std::clamp(static_cast<float>(mark.label.size())*font*.56f+9.f,12.f,145.f);
        const float x=xy[0]-ww/2,y=xy[1]-btn_h/2;
        small_box(x,y,ww,btn_h,alpha(theme.accent,.84f),theme.rad(1));
        small_box(x+1,y+1,ww-2,btn_h-2,theme.bg2,std::max(1.f,theme.rad(1)-1));
        label(mark.label,x+4,y+2,ww-8,std::max(10.f,font*.88f));
        hit(x,y,ww,btn_h,[&model,point=mark.position]{model.jump(point);});
    }
    map.end=ui.scene().rectangles.size(); ui.clip(map,{.x=p,.y=p,.width=cw,.height=ch});
    if (model.full) {
        small_box(cx-7,cy,14,1,theme.accent2); small_box(cx,cy-7,1,14,theme.accent2);
        const std::string coords=std::format("x: {:.0f}  y: {:.0f}  zoom: {:.3f}",model.center.x,model.center.y,ratio);
        const float coords_width=std::min(cw-2*p,std::max(160.f,(coords.size()+1.f)*font*.67f));
        small_box(2*p,h-btn_h-2*p,coords_width,btn_h,theme.bg2,theme.rad(1));
        label(coords,3*p,h-btn_h-p,coords_width-2*p);
    }
    if (!model.seen_windows || !model.valid_camera)
        label(model.wm=="driftwm" || model.wm=="zwwm" ? "Жду данные оконного менеджера…" : "MiniMap: нужен DriftWM или ZWWM",
            2*p,2*p,std::max(1.f,cw-80.f),std::max(10.f,font*.9f));
    if (!model.error.empty()) label(model.error,2*p,h-2*btn_h-2*p,std::max(1.f,cw-2*p));
    const auto icon_button=[&](std::string id,dycon::Visual visual,float x,std::function<void()> action) {
        const float side=std::min(18.f,btn_h-4.f);
        ButtonProps bp;
        bp.id="minimap."+id; bp.width=btn_h; bp.height=btn_h; bp.depth=1.f; bp.place={.x=x,.y=p};
        if(interactive) bp.on_click=std::move(action);
        const facet::Children contents([&](vw::Ui& child_ui) {
            return std::vector<vw::Widget>{dycon::draw(child_ui,visual,side,text_color("font"),
                {.x=(btn_h-side)*.5f,.y=(btn_h-side)*.5f})};
        },ui);
        return Button(ui,bp,contents);
    };
    const float map_pose=animate("minimap.full.icon",model.full?1.f:0.f,.18f*animations());
    icon_button("full",{dycon::Glyph::map_expand,dycon::Glyph::map_shrink,map_pose},p+cw-btn_h,[&model]{model.expand();});
    icon_button("center",{dycon::Glyph::map_center,dycon::Glyph::map_center},p+cw-2*btn_h-g,[&model]{model.re_center();});
    if (model.full && cw>=4*btn_h+2*g) {
        const float iw=std::min(104.f,cw-2*btn_h-2*g);
        button("icons",model.outline_icons?"Контурные":"Обычные",p+cw-2*btn_h-2*g-iw,p,iw,
            [&model]{model.outline_icons=!model.outline_icons;});
    }

    if (side>0) {
        const float sx=p+cw+g, total=std::max(1.f,ch-3*btn_h-4*g);
        small_box(sx,p,side,ch,alpha(theme.bg2,.83f),theme.rad(1));
        label("Waypoints",sx+p,2*p,side-2*p,font,true);
        const float top=p+btn_h+g, step=btn_h+g;
        const float limit=std::max(0.f,step*static_cast<float>(model.waypoints.size())-total);
        model.list_offset=std::clamp(model.list_offset,0.f,limit);
        auto scroll=ui.rectangle({.width=side,.height=total,.color={0,0,0,0},.place={.x=sx,.y=top},
            .input={.on_scroll=[&model,limit](const vw::ScrollEvent& e) {
                model.list_offset=std::clamp(model.list_offset+static_cast<float>(e.delta),0.f,limit);
            }}});
        for (std::size_t i=0;i<model.waypoints.size();++i) {
            const auto& a=model.waypoints[i];
            const float y=top+step*static_cast<float>(i)-model.list_offset;
            if (y+btn_h<=top || y>=top+total) continue;
            const bool confirm=model.pending_delete && *model.pending_delete==a.raw;
            button("point."+std::to_string(i),confirm?"Удалить? "+a.label:a.label,sx+p,y,side-2*p,
                [&model,a]{if (model.deleting) model.erase_waypoint(a.raw); else model.jump(a.position);},
                confirm,true);
        }
        scroll.end=ui.scene().rectangles.size(); ui.clip(scroll,{.x=sx,.y=top,.width=side,.height=total});
        button("add","+ Добавить точку",sx+p,h-p-2*btn_h-2*g,side-2*p,[&model]{model.begin_add();},false,true);
        button("remove",model.deleting?"Готово":"Удалить точку",sx+p,h-p-btn_h-g,side-2*p,
            [&model]{model.deleting=!model.deleting;model.pending_delete.reset();},model.deleting,true);
    }
    if (model.editing) {
        const float fw=std::min(300.f,std::max(1.f,w-4*p)), fx=(w-fw)/2, fy=std::max(p,(h-5*(btn_h+g))/2);
        small_box(0,0,w,h,{0,0,0,.4f});
        ui.rectangle({.width=w,.height=h,.color={0,0,0,0},.place={.x=0,.y=0},.input={.on_click=[](const vw::ClickEvent&){}}});
        const float x=fx+2*p, ww=fw-4*p;
        small_box(fx,fy,fw,5*(btn_h+g)+p,theme.bg1,theme.rad(0));
        label("Новая точка",x,fy+p,ww,font,true);
        auto field=[&](std::string id,std::string& value,float y,std::string placeholder,bool focus=false){
            InputProps spec; spec.id="minimap.edit."+std::to_string(model.form_epoch)+"."+id;
            spec.text=value; spec.placeholder=std::move(placeholder); spec.width=ww; spec.height=btn_h;
            spec.place={.x=x,.y=y}; spec.autofocus=focus; spec.max_length=96;
            spec.on_text_changed=[dest=&value](const std::string& s){*dest=s;};
            spec.on_submit=[&model](const std::string&){model.add();};
            Input(ui,spec);
        };
        field("x",model.input_x,fy+btn_h+g,"X");
        field("y",model.input_y,fy+2*(btn_h+g),"Y");
        field("label",model.input_label,fy+3*(btn_h+g),"Название",true);
        button("confirm","Сохранить",x,fy+4*(btn_h+g),ww*.55f,[&model]{model.add();},true);
        button("cancel","Отмена",x+ww*.55f+g,fy+4*(btn_h+g),ww*.45f-g,[&model]{model.editing=false;});
    }
    frame.end=ui.scene().rectangles.size();
    return frame;
}
}
