#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vw/vw.hpp>

namespace JES {

struct VarsData;

class Osd {
public:
    Osd(int update_fd, std::string scripts, std::filesystem::path plugins, bool quiet=false);
    ~Osd();
    void stop();
    void reload_plugins(bool force=false);
    bool refresh_events();
    void set_quiet(bool quiet);
    bool consume(const VarsData* vars = nullptr);
    int deadline_fd() const;
    bool expire();
    void draw(vw::Ui& ui, const vw::Output& output, float bottom_inset = 0.f);

private:
    struct State;
    std::unique_ptr<State> state_;
};

}
