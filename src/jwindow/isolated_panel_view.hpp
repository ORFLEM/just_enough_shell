#pragma once
#include "jes_lib/jes_components.hpp"
#include "plugin_host/client.hpp"
#include <memory>
#include <unordered_map>

namespace JES::isolated_panel {

struct UiState {
    struct Draft {std::string text,revision;};
    std::shared_ptr<Draft> composer=std::make_shared<Draft>();
    std::unordered_map<std::string,std::shared_ptr<Draft>> fields;
    bool composer_seen=false, timeline_changed=false;
    float timeline_max=0;
};

using Submit=std::function<void(std::string,std::string)>;

inline vw::Widget render(vw::Ui& ui,const Result& data,UiState& state,const std::string& id,
                         float width,float height,float pad,float gap,float font,const Submit& submit) {
    using namespace spectralium;
    const float inner=std::max(1.f,width-2.f*pad);
    const float row_h=std::max(24.f,font+2.f*pad);
    const float composer_h=data.composer?std::min(5.f*row_h,height*.25f):0.f;
    float available=std::max(1.f,height-2.f*pad-(composer_h>0?composer_h+gap:0));
    const bool timeline=!data.timeline.empty()||data.composer.has_value();
    const float actions_wanted=std::max(0.f,float(data.rows.size())*(row_h+gap)-gap);
    const float control_h=std::min(actions_wanted,timeline?available*.28f:available);
    const facet::Children body([&](vw::Ui& w){
        std::vector<vw::Widget> out;
        const facet::Children empty([](vw::Ui&){return std::vector<vw::Widget>{};},w);
        if(control_h>0) {
            std::vector<vw::Widget> rows;
            std::unordered_map<std::string,bool> fields_seen;
            for(const auto& row:data.rows) {
                if(row.field) {
                    if(!fields_seen.emplace(row.action,true).second)continue;
                    auto& slot=state.fields[row.action];
                    if(!slot)slot=std::make_shared<UiState::Draft>(UiState::Draft{row.field->value,{}});
                    const auto draft=slot;
                    rows.push_back(Input(w,{.id=id+".field."+row.action,.text=draft->text,
                        .placeholder=row.field->placeholder.empty()?row.text:row.field->placeholder,
                        .width=inner,.height=row_h,.password=row.field->password,
                        .on_text_changed=[draft](const std::string& text){draft->text=text;},
                        .on_submit=[submit,action=row.action,password=row.field->password,draft,id](const std::string& text){
                            submit(action,text);
                            if(password){draft->text.clear();vw::reset_text_field(id+".field."+action);}
                        }}));
                } else if(!row.action.empty()) {
                    rows.push_back(Button(w,{.id=id+".control."+std::to_string(rows.size()),.label=row.text,
                        .width=inner,.height=row_h,.on_click=[submit,action=row.action]{submit(action,{});}},empty));
                } else {
                    rows.push_back(Text(w,{.text=row.text,.size=font,.max_width=inner,.max_lines=1}));
                }
            }
            std::erase_if(state.fields,[&](const auto& pair){return !fields_seen.contains(pair.first);});
            if(!rows.empty())out.push_back(w.scrollbox(rows,{.id=id+".controls",.width=inner,.height=control_h,
                .gap=gap,.place={.x=pad,.y=pad}}));
        }
        if(timeline) {
            const auto viewport=std::max(1.f,available-control_h-(control_h>0?gap:0));
            std::vector<vw::Widget> lines;
            float content=0;
            for(const auto& line:data.timeline) {
                const auto muted=line.style=="muted"||line.role=="system";
                const auto color=muted?"base05":line.style=="accent"||line.role=="user"?"accent":"font";
                auto item=Text(w,{.text=line.text,.color=color,.size=font,.bold=line.style=="heading",
                    .max_width=inner-2.f*pad,.max_lines=24});
                content+=item.height+gap; lines.push_back(item);
            }
            const auto timeline_id=id+".timeline";
            const float max_scroll=std::max(0.f,content+2.f*pad-gap-viewport);
            const bool near_bottom=state.timeline_max-vw::scroll_offset(timeline_id)<3.f*font;
            if(state.timeline_changed&&data.scroll_to_end&&near_bottom)vw::set_scroll_offset(timeline_id,max_scroll);
            state.timeline_changed=false;
            state.timeline_max=max_scroll;
            if(!lines.empty())out.push_back(w.scrollbox(lines,{.id=timeline_id,.width=inner,.height=viewport,
                .gap=gap,.padding=pad,.place={.x=pad,.y=pad+control_h+(control_h>0?gap:0)}}));
        }
        if(data.composer) {
            const auto& props=*data.composer;
            const auto editor=id+".composer";
            const auto draft=state.composer;
            if(!state.composer_seen||(!props.revision.empty()&&draft->revision!=props.revision)) {
                draft->text=props.value; draft->revision=props.revision;
                state.composer_seen=true;
                vw::reset_text_field(editor);
            }
            const float send_w=std::clamp(inner*.2f,80.f,150.f);
            const float y=height-pad-composer_h;
            const auto send=[submit,action=props.action,enabled=props.enabled](const std::string& text) {
                if(enabled&&!text.empty())submit(action,text);
            };
            out.push_back(Input(w,{.id=editor,.text=draft->text,.placeholder=props.placeholder,
                .width=std::max(1.f,inner-send_w-gap),.height=composer_h,
                .autofocus=true,.multiline=true,.place={.x=pad,.y=y},
                .on_text_changed=[draft](const std::string& text){draft->text=text;},.on_submit=send}));
            out.push_back(Button(w,{.id=id+".send",.label=props.send_label.empty()?"Отправить":props.send_label,
                .place={.x=pad+inner-send_w,.y=y+composer_h-row_h},.width=send_w,.height=row_h,
                .on_click=[draft,send]{send(draft->text);}},empty));
        }
        return out;
    },ui);
    return Rectangle(ui,{.color="bg1",.width=width,.height=height},body);
}

} // namespace JES::isolated_panel
