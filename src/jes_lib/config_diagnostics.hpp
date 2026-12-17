#pragma once

#include <filesystem>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace JES {

struct ConfigDiagnostics {
    std::vector<std::string> messages;
    bool operator==(const ConfigDiagnostics&) const = default;

    void add(const std::filesystem::path& file, std::string message) {
        const auto text=file.filename().string()+": "+std::move(message);
        std::cerr << "[config] " << text << '\n';
        if (messages.size()<32) messages.push_back(text);
    }
};

} // namespace JES
