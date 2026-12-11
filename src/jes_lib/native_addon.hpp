#pragma once
#include <vw/vw.hpp>
#include <cstdint>

namespace JES {
inline constexpr std::uint32_t native_addon_abi=1;
// Build an extension against the same JES and VW revision as the host.
struct NativeAddonApi {
    std::uint32_t abi;
    void* (*create)(const char* directory);
    void (*visible)(void*,const char* panel); // nullptr when hidden / disabled
    bool (*tick)(void*);
    vw::Widget (*draw)(void*,const char* panel,vw::Ui&,float width,float height,float pad,float gap,float font);
};
using NativeAddonEntry=const NativeAddonApi* (*)();
}
