#include "jes_shader.hpp"
#include "jes_components.hpp"
#include "jes_shader_manager.hpp"

#include <filesystem>
#include <iostream>

namespace JES::spectralium {

std::vector<float> shader_theme_data(const ShaderSchema& schema) {
    ShaderVars values;
    for (const auto& field : schema.fields) {
        if (!std::holds_alternative<vw::Color>(field.fallback)) continue;
        if (field.name == "accent") values.emplace(field.name, theme.accent);
        if (field.name == "dark") values.emplace(field.name, theme.bg2);
        if (field.name == "mid") values.emplace(field.name, theme.bg1);
    }
    return schema.pack(values);
}

namespace {
vw::Widget render(vw::Ui& ui, const ShaderProps& props, const ShaderVars* vars) {
    auto path = std::filesystem::path(props.path);
    if (path.extension() == ".qsb") path.replace_extension(".comp");

    std::string binary;
    std::vector<float> data;
    if (path.extension() == ".vws") {
        binary = path.string();
    } else if (const auto artifact = ShaderManager::instance().get(path.string())) {
        try {
            data = vars ? artifact->schema.pack(*vars) : shader_theme_data(artifact->schema);
            binary = artifact->binary;
        } catch (const std::exception& error) {
            static std::string last;
            if (last != error.what()) {
                last = error.what();
                std::cerr << "[shader] parameters: " << last << '\n';
            }
        }
    }

    const auto clock = binary.empty() ? std::array<float, 4>{} : shader_clock();
    return ui.rectangle({.width = props.width, .height = props.height,
        .radius = resolve_radius(props.radius, props.depth, 1),
        .color = theme.bg2, .shader = std::move(binary), .shader_params = clock,
        .shader_data = std::move(data), .place = resolve_place(props.place, props.depth, false)});
}
}

vw::Widget draw_shader(vw::Ui& ui, const ShaderProps& props, const ShaderVars& vars) {
    return render(ui, props, &vars);
}

vw::Widget Shader(vw::Ui& ui, const ShaderProps& props) {
    return render(ui, props, nullptr);
}
}
