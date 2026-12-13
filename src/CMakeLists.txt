set(JES_ASSET_DIR "${CMAKE_INSTALL_DATADIR}/my-widget")
set(JES_LICENSE_DIR "${CMAKE_INSTALL_DATADIR}/licenses/jes-shell")
# A raw checkout can run the build using the same relative resource layout.
set(JES_BUILD_ASSETS "${PROJECT_BINARY_DIR}/share/my-widget")
file(MAKE_DIRECTORY "${JES_BUILD_ASSETS}/scripts" "${JES_BUILD_ASSETS}/shaders"
    "${JES_BUILD_ASSETS}/wallpaper-shaders" "${JES_BUILD_ASSETS}/launcher-icons")

# ── Зависимости ───────────────────────────────────────────────
find_package(vw CONFIG REQUIRED)
find_program(GLSLC glslc REQUIRED)
find_program(JES_GO_EXECUTABLE go REQUIRED)
find_package(Threads REQUIRED)
find_package(Fontconfig REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(tomlplusplus REQUIRED)


# ── 1. Библиотека JES ─────────────────────────────────────────
add_library(jes_lib STATIC
    jes_lib/jes_bundled_fonts.cpp
    jes_lib/jes_components.cpp
    jes_lib/jes_input.cpp
    jes_lib/jes_shader.cpp
    jes_lib/jes_shader_manager.cpp
    jes_lib/jes_shader_vars.cpp
    jes_lib/jes_slider.cpp
    jes_lib/jes_divider.cpp
    jes_lib/jes_spacer.cpp
    jes_lib/jes_layout.cpp
    jes_lib/jes_clip.cpp
    jes_lib/jes_image.cpp
    jes_lib/jes_marquee.cpp
)
target_include_directories(jes_lib PUBLIC . jes_lib)
target_link_libraries(jes_lib PUBLIC
    vw::vw
    Threads::Threads
    Fontconfig::Fontconfig
    nlohmann_json::nlohmann_json
)

if(JES_BUNDLE_VW_SHADERC)
    get_target_property(vw_includes vw::vw INTERFACE_INCLUDE_DIRECTORIES)
    find_file(JES_VW_SHADER_HEADER NAMES vw/shader.glsl HINTS ${vw_includes} NO_DEFAULT_PATH REQUIRED)
    file(RELATIVE_PATH JES_PRIVATE_ASSETS "${CMAKE_INSTALL_FULL_BINDIR}"
        "${CMAKE_INSTALL_FULL_DATADIR}/my-widget")
    target_compile_definitions(jes_lib PRIVATE JES_PRIVATE_ASSETS="${JES_PRIVATE_ASSETS}")
    install(PROGRAMS "$<TARGET_FILE:vw::shaderc>" DESTINATION "${JES_ASSET_DIR}/tools")
    install(FILES "${JES_VW_SHADER_HEADER}" DESTINATION "${JES_ASSET_DIR}/shader-include/vw")
    get_filename_component(vw_prefix "${JES_VW_SHADER_HEADER}/../../.." ABSOLUTE)
    install(FILES "${vw_prefix}/share/licenses/jes-shell/vw"
        "${vw_prefix}/share/licenses/jes-shell/zwwm"
        "${vw_prefix}/share/licenses/jes-shell/quickjs" DESTINATION "${JES_LICENSE_DIR}/sdk")
else()
    target_compile_definitions(jes_lib PRIVATE JES_SHADERC_PATH="$<TARGET_FILE:vw::shaderc>")
endif()
find_program(JES_GLSLC_EXECUTABLE NAMES glslc HINTS ENV VW_GLSLC)
if(JES_GLSLC_EXECUTABLE)
    target_compile_definitions(jes_lib PRIVATE JES_GLSLC_PATH="${JES_GLSLC_EXECUTABLE}")
endif()


# ── 2. Facet ─────────────────────────────────────────────────
facet_register_module(
    NAME "JES.spectralium"
    HEADER "jes_components.hpp"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bar/hbar.facet.hpp"
    SOURCE bar/hbar.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bar/vbar.facet.hpp"
    SOURCE bar/vbar.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bar/popups/player.facet.hpp"
    SOURCE bar/popups/player.facet
    MODULE "JES.spectralium"
)

# ── 3. Бинарник ──────────────────────────────────────────────
# ── 3. Бинарник ──────────────────────────────────────────────
facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/launch/launcher.facet.hpp"
    SOURCE launch/launcher.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bar/popups/panels.facet.hpp"
    SOURCE bar/popups/panels.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bar/popups/calendar.facet.hpp"
    SOURCE bar/popups/calendar.facet
    MODULE "JES.spectralium"
)
facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/power/power.facet.hpp"
    SOURCE power/power.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bar/popups/weather.facet.hpp"
    SOURCE bar/popups/weather.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/wallpaper/picker.facet.hpp"
    SOURCE wallpaper/picker.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/screenpicker/selection.facet.hpp"
    SOURCE screenpicker/selection.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/notifications/card.facet.hpp"
    SOURCE notifications/card.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/osd/osd.facet.hpp"
    SOURCE osd/osd.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/lock/preview.facet.hpp"
    SOURCE lock/preview.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/jwindow/window.facet.hpp"
    SOURCE jwindow/window.facet
    MODULE "JES.spectralium"
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/btime/btime.facet.hpp"
    SOURCE btime/btime.facet
)

facet_compile(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/minimap/minimap.facet.hpp"
    SOURCE minimap/minimap.facet
)

add_executable(jes-daemon
    main.cpp 
    vars.cpp 
    bar/bar.cpp
    bar/popups/player.cpp
    bar/popups/panels.cpp
    bar/popups/calendar.cpp
    bar/popups/weather.cpp
    power/power.cpp
    wallpaper/wallpaper.cpp
    screenpicker/screenpicker.cpp
    roundCorners/screen_corner.cpp
    CoreAura/overlay.cpp
    notifications/cards.cpp
    osd/osd.cpp
    utils/cava.cpp
    utils/jes_ipc.cpp
    launch/launcher.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/launch/launcher.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/bar/hbar.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/bar/vbar.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/bar/popups/player.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/bar/popups/panels.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/bar/popups/calendar.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/bar/popups/weather.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/power/power.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/wallpaper/picker.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/lock/preview.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/jwindow/window.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/btime/btime.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/minimap/minimap.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/screenpicker/selection.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/notifications/card.facet.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/osd/osd.facet.hpp"
)

add_executable(jes-ipc
    jes-ipc.cpp
)

target_link_libraries(jes-daemon PRIVATE ${CMAKE_DL_LIBS}
    jes_lib 
    vw::facet
    tomlplusplus::tomlplusplus
)

target_include_directories(jes-daemon PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}"
    jes_lib
)

add_executable(jes-theme-index wallpaper/theme_index.cpp)
target_include_directories(jes-theme-index PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(jes-theme-index PRIVATE nlohmann_json::nlohmann_json)

install(TARGETS jes-daemon jes-ipc jes-theme-index
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

set(JES_RELEASE_VERSION "" CACHE STRING "Version label for a tagged JES installation")
if(JES_RELEASE_VERSION)
    if(NOT JES_RELEASE_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
        message(FATAL_ERROR "Invalid JES_RELEASE_VERSION: ${JES_RELEASE_VERSION}")
    endif()
    # Keep the source CLI runnable; stamp only the staged copy for release builds.
    file(READ jes-cli jes_cli)
    string(REGEX REPLACE "echo \"v[0-9]+[.][0-9]+[.][0-9]+\"" "echo \"v${JES_RELEASE_VERSION}\""
        jes_cli "${jes_cli}")
    file(WRITE "${PROJECT_BINARY_DIR}/jes-cli" "${jes_cli}")
    install(PROGRAMS "${PROJECT_BINARY_DIR}/jes-cli" DESTINATION "${CMAKE_INSTALL_BINDIR}")
else()
    install(PROGRAMS jes-cli DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
foreach(config config.toml wallpaper.toml)
    configure_file("config-defaults/${config}" "${JES_BUILD_ASSETS}/config-defaults/${config}" COPYONLY)
    install(FILES "config-defaults/${config}" DESTINATION "${JES_ASSET_DIR}/config-defaults")
endforeach()
install(FILES completions/jes-cli.bash
    DESTINATION "${CMAKE_INSTALL_DATADIR}/bash-completion/completions"
    RENAME jes-cli
)

# Package the same scripts, native helpers and assets on every distro.
# Deliberately exclude accidental text files and checked-in ELF artifacts.
set(JES_SCRIPT_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/scripts")
file(GLOB_RECURSE JES_SCRIPTS CONFIGURE_DEPENDS RELATIVE "${JES_SCRIPT_SOURCE}"
    "${JES_SCRIPT_SOURCE}/*.sh" "${JES_SCRIPT_SOURCE}/*.py")
foreach(script IN LISTS JES_SCRIPTS)
    get_filename_component(folder "${script}" DIRECTORY)
    configure_file("${JES_SCRIPT_SOURCE}/${script}" "${JES_BUILD_ASSETS}/scripts/${script}" COPYONLY)
    file(READ "${JES_SCRIPT_SOURCE}/${script}" prefix LIMIT 2)
    if(prefix MATCHES "^#!")
        install(PROGRAMS "${JES_SCRIPT_SOURCE}/${script}" DESTINATION "${JES_ASSET_DIR}/scripts/${folder}")
    else()
        install(FILES "${JES_SCRIPT_SOURCE}/${script}" DESTINATION "${JES_ASSET_DIR}/scripts/${folder}")
    endif()
endforeach()

# Build only the Go commands still used by VW; QML commands are not packaged.
set(JES_GO_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/helpers/go")
set(JES_GO_OUTPUT "${JES_BUILD_ASSETS}/scripts")
if(NOT EXISTS "${JES_GO_SOURCE}/vendor/modules.txt")
    message(FATAL_ERROR "The source package is missing the vendored Go helpers in src/helpers/go")
endif()
file(GLOB_RECURSE JES_GO_INPUTS CONFIGURE_DEPENDS
    "${JES_GO_SOURCE}/cmd/*.go" "${JES_GO_SOURCE}/vendor/*")
function(jes_add_go_helper target command)
    set(out "${JES_GO_OUTPUT}/${target}")
    add_custom_command(OUTPUT "${out}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${JES_GO_OUTPUT}"
        COMMAND "${CMAKE_COMMAND}" -E env
            "CGO_ENABLED=1" "GOPROXY=off" "GOSUMDB=off" "GOTOOLCHAIN=local"
            "GOWORK=off" "GOFLAGS=" "GOCACHE=${CMAKE_CURRENT_BINARY_DIR}/go-cache"
            "GOMODCACHE=${CMAKE_CURRENT_BINARY_DIR}/go-module-cache"
            "${JES_GO_EXECUTABLE}" build -p=2 -mod=vendor -trimpath -buildvcs=false
            "-ldflags=-B gobuildid" -o "${out}" "./cmd/${command}"
        WORKING_DIRECTORY "${JES_GO_SOURCE}"
        DEPENDS "${JES_GO_SOURCE}/go.mod" "${JES_GO_SOURCE}/go.sum" ${JES_GO_INPUTS}
        VERBATIM)
    add_custom_target("jes-go-${target}" ALL DEPENDS "${out}")
    install(PROGRAMS "${out}" DESTINATION "${JES_ASSET_DIR}/scripts")
endfunction()
jes_add_go_helper(Cava-internal cava-internal)
foreach(helper audio bluetooth cal music network)
    jes_add_go_helper("${helper}" "${helper}")
endforeach()

# Shared packaging payload, registered privately by jes-daemon and jes-lock.
file(RELATIVE_PATH JES_INSTALLED_FONTS "${CMAKE_INSTALL_FULL_BINDIR}"
    "${CMAKE_INSTALL_FULL_DATADIR}/my-widget/fonts")
target_compile_definitions(jes_lib PRIVATE JES_INSTALLED_FONTS="${JES_INSTALLED_FONTS}")
foreach(face Regular Bold Italic BoldItalic)
    set(font "MononokiNerdFontPropo-${face}.ttf")
    configure_file("fonts/mononoki/${font}" "${JES_BUILD_ASSETS}/fonts/${font}" COPYONLY)
    install(FILES "fonts/mononoki/${font}" DESTINATION "${JES_ASSET_DIR}/fonts")
endforeach()
configure_file("fonts/faux-hanamin/FauxHanamin.ttf"
    "${JES_BUILD_ASSETS}/fonts/FauxHanamin.ttf" COPYONLY)
install(FILES fonts/faux-hanamin/FauxHanamin.ttf DESTINATION "${JES_ASSET_DIR}/fonts")
install(FILES fonts/faux-hanamin/LICENSE.txt fonts/faux-hanamin/UPSTREAM
    DESTINATION "${JES_LICENSE_DIR}/fonts/faux-hanamin")
install(FILES fonts/mononoki/LICENSE.txt fonts/mononoki/UPSTREAM
    DESTINATION "${JES_LICENSE_DIR}/fonts/mononoki")

install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${JES_LICENSE_DIR}")
file(GLOB_RECURSE JES_GO_LICENSES RELATIVE "${JES_GO_SOURCE}/vendor"
    "${JES_GO_SOURCE}/vendor/*/LICENSE*" "${JES_GO_SOURCE}/vendor/*/NOTICE*"
    "${JES_GO_SOURCE}/vendor/*/COPYING*" "${JES_GO_SOURCE}/vendor/*/PATENTS*")
foreach(document IN LISTS JES_GO_LICENSES)
    get_filename_component(folder "${document}" DIRECTORY)
    install(FILES "${JES_GO_SOURCE}/vendor/${document}"
        DESTINATION "${JES_LICENSE_DIR}/go/${folder}")
endforeach()
add_executable(jes-shader-prepare shaders/prepare.cpp jes_lib/jes_shader_vars.cpp)
target_include_directories(jes-shader-prepare PRIVATE jes_lib)
foreach(shader bg)
    set(src "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}.jes.comp")
    set(comp "${CMAKE_CURRENT_BINARY_DIR}/${shader}.comp")
    set(vws "${JES_BUILD_ASSETS}/shaders/${shader}.vws")
    add_custom_command(OUTPUT "${comp}" COMMAND jes-shader-prepare "${src}" "${comp}" DEPENDS jes-shader-prepare "${src}" VERBATIM)
    vw_compile_shader(OUTPUT "${vws}" SOURCE "${comp}")
    add_custom_target(jes-shader-${shader} ALL DEPENDS "${vws}")
    install(FILES "${src}" "${vws}" DESTINATION "${JES_ASSET_DIR}/shaders")
endforeach()

vw_compile_shader(OUTPUT "${JES_BUILD_ASSETS}/shaders/popup-bridge.vws"
    SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/popup-bridge.comp")
add_custom_target(jes-shader-popup-bridge ALL DEPENDS "${JES_BUILD_ASSETS}/shaders/popup-bridge.vws")
add_dependencies(jes-daemon jes-shader-popup-bridge)
install(FILES "${JES_BUILD_ASSETS}/shaders/popup-bridge.vws" DESTINATION "${JES_ASSET_DIR}/shaders")

foreach(shader aurora_drift aurora_drift1 raindrops road clock-test)
    set(asset "${JES_BUILD_ASSETS}/wallpaper-shaders/${shader}.vws")
    vw_compile_shader(OUTPUT "${asset}"
        SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/wallpaper/${shader}.frag.comp")
    add_custom_target(jes-wallpaper-${shader} ALL DEPENDS "${asset}")
    add_dependencies(jes-daemon jes-wallpaper-${shader})
    install(FILES "${asset}" DESTINATION "${JES_ASSET_DIR}/wallpaper-shaders")
endforeach()

vw_compile_shader(OUTPUT "${JES_BUILD_ASSETS}/shaders/screenpicker.vws"
    SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/screenpicker.comp")
add_custom_target(jes-shader-screenpicker ALL DEPENDS "${JES_BUILD_ASSETS}/shaders/screenpicker.vws")
add_dependencies(jes-daemon jes-shader-screenpicker)
install(FILES "${JES_BUILD_ASSETS}/shaders/screenpicker.vws" DESTINATION "${JES_ASSET_DIR}/shaders")

vw_compile_shader(OUTPUT "${JES_BUILD_ASSETS}/shaders/coreaura-border.vws"
    SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/coreaura-border.comp")
add_custom_target(jes-shader-coreaura ALL DEPENDS "${JES_BUILD_ASSETS}/shaders/coreaura-border.vws")
add_dependencies(jes-daemon jes-shader-coreaura)
install(FILES "${JES_BUILD_ASSETS}/shaders/coreaura-border.vws" DESTINATION "${JES_ASSET_DIR}/shaders")


# Standalone opt-in locker. It is not started or bound by the JES package.
if(JES_BUILD_LOCKSCREEN)
    facet_compile(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/lock/session.facet.hpp"
        SOURCE lock/session.facet
        MODULE "JES.spectralium"
    )
    add_executable(jes-lock lock/session.cpp "${CMAKE_CURRENT_BINARY_DIR}/lock/session.facet.hpp")
    target_include_directories(jes-lock PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(jes-lock PRIVATE jes_lib tomlplusplus::tomlplusplus)
    install(TARGETS jes-lock RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

# Explicit test target; it keeps fixtures off the user's live plugin directory.
add_executable(jes-plugin-center-test EXCLUDE_FROM_ALL bar/popups/plugin_center_test.cpp)
target_link_libraries(jes-plugin-center-test PRIVATE jes_lib vw::facet tomlplusplus::tomlplusplus)
add_custom_target(check-plugin-center
    COMMAND jes-plugin-center-test
    DEPENDS jes-plugin-center-test
)
add_custom_target(verify-plugin-center ALL DEPENDS check-plugin-center)

add_executable(jes-external-addons-test EXCLUDE_FROM_ALL jes_lib/external_addons_test.cpp)
target_link_libraries(jes-external-addons-test PRIVATE jes_lib vw::facet)

# Native Jwindow modules are separately built and installed, never included by default.
set_target_properties(jes-daemon PROPERTIES ENABLE_EXPORTS ON)
target_link_libraries(jes-daemon PRIVATE ${CMAKE_DL_LIBS})
set(JES_SYSTEMD_LIBRARY "" CACHE FILEPATH "Optional runtime path to libsystemd")
if(JES_SYSTEMD_LIBRARY)
    target_compile_definitions(jes-daemon PRIVATE JES_SYSTEMD_LIBRARY="${JES_SYSTEMD_LIBRARY}")
endif()

set(JES_EXTERNAL_NATIVE "" CACHE PATH "Optional external module source")
set(JES_EXTERNAL_NATIVE_OUTPUT "" CACHE PATH "Separate install destination for an external module")
if(JES_EXTERNAL_NATIVE AND JES_EXTERNAL_NATIVE_OUTPUT)
    add_subdirectory("${JES_EXTERNAL_NATIVE}" external-native)
endif()

# Keep original Lucide SVGs and the license reproducible; runtime uses
# the white-spectrum copies so recoloring doesn't invalidate the raster cache.
file(COPY launch/icons/tintable/ DESTINATION "${JES_BUILD_ASSETS}/launcher-icons")
install(DIRECTORY launch/icons/tintable/ DESTINATION "${JES_ASSET_DIR}/launcher-icons")
install(FILES launch/icons/LICENSE launch/icons/UPSTREAM-REVISION DESTINATION "${JES_ASSET_DIR}/launcher-icons")
