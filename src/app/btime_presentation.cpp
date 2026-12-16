#include "app/btime_presentation.hpp"
#include "btime/btime.facet.hpp"
#include "jes_lib/theme_motion.hpp"
#include "wallpaper/wallpaper.hpp"
#include <ctime>
#include <utility>

namespace JES::app {
namespace bt = JES::btime;

void BtimePresentation::mount(vw::App& app, const JES::Wallpaper& wall, const JES::ThemeMotion& motion) {
    const auto path = JES::UiState::location();
    memory = JES::UiState(path.empty() ? std::filesystem::path{} : path.parent_path() / "btime-state.json");
    restored = JES::UiState::text(memory.load(), "btimeInk");
    if (const auto i = std::ranges::find(bt::roles, restored); i != bt::roles.end())
        ink.index = int(i - bt::roles.begin());

    // Mouse-transparent writing, behind normal windows; color belongs only to Btime.
    app.surface([this, &wall, &motion](vw::Ui& ui) {
        const auto outputs = vw::outputs();
        if (outputs.empty()) return;
        auto output = std::find_if(outputs.begin(), outputs.end(),
                                   [](const auto& o) { return o.x == 0 && o.y == 0; });
        if (output == outputs.end()) output = outputs.begin();

        const auto now = std::time(nullptr);
        std::tm local{};
        if (!localtime_r(&now, &local)) return;
        char date[16]{}, weekday[64]{};
        if (!std::strftime(date, sizeof date, "%d-%m-%y", &local) ||
            !std::strftime(weekday, sizeof weekday, "%A", &local)) return;

        const bool adaptive=wall.enabled &&
            (wall.mode=="image" || wall.mode=="video");
        const auto sample=adaptive ? wall.appearance() : nullptr;
        const bool usable=sample && !sample->btime_view.empty() &&
            sample->native_source==wall.selected && sample->native_video==(wall.mode=="video") &&
            sample->btime_output_w==int(output->width) && sample->btime_output_h==int(output->height);
        const auto current=usable ? ink : bt::Ink{};
        auto accent=JES::theme.color(std::string(bt::roles[current.index]));
        accent[3]=current.alpha(0);
        const std::string date_text(date), weekday_text(weekday);
        const auto day = views::BtimeDate(ui, date_text, accent);
        accent[3]=current.alpha(1);
        const auto week = views::BtimeWeekday(ui, weekday_text, accent);
        const float width = std::max(day.width, week.width);
        const float height=std::max(120.f,day.height+3.f+week.height);
        if (usable && !motion.running && output->width && output->height) {
            const float ow=output->width, oh=output->height;
            const auto zone=[&](float w,float h,float top) {
                return bt::Rect{(ow-15.f-w)/ow,(oh-height+top)/oh,w/ow,h/oh};
            };
            const std::array zones{zone(day.width,day.height,0),zone(week.width,week.height,day.height+3.f)};
            bt::Palette colors{};
            for(std::size_t i=0;i<colors.size();++i) {
                const auto c=JES::theme.color(std::string(bt::roles[i]));
                colors[i]={c[0],c[1],c[2]};
            }
            if(sample!=last_sample || colors!=last_palette || zones!=last_zones) {
                last_sample=sample; last_palette=colors; last_zones=zones;
                if(const auto choice=bt::choose(sample->btime_view,zones,colors)) {
                    if(*choice!=ink) repaint=true;
                    if(choice->index!=ink.index || restored.empty()) save=true;
                    ink=*choice;
                }
            }
        }
        ui.move(day, width - day.width, 0.f);
        ui.move(week, width - week.width, day.height + 3.f);
        ui.surface({.width = width, .height = height,
                    .anchor = vw::anchor::bottom_right, .layer = vw::Layer::bottom,
                    .margin = {0, 15, 0, 0},
                    .surface_namespace = "time", .output = output->name,
                    .input_regions = std::vector<std::array<std::int32_t, 4>>{}});
    });
}

bool BtimePresentation::tick() {
    if (std::exchange(save, false))
        memory.save({{"btimeInk", std::string(bt::roles[ink.index])}});
    return std::exchange(repaint, false);
}

} // namespace JES::app
