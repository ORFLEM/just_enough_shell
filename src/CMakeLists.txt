set(JES_BWRAP_EXECUTABLE "/usr/bin/bwrap" CACHE FILEPATH "Trusted Bubblewrap executable")
if(NOT IS_ABSOLUTE "${JES_BWRAP_EXECUTABLE}")
    message(FATAL_ERROR "JES_BWRAP_EXECUTABLE must be absolute")
endif()
# Set on each consumer of the header-only Jwindow plugin runtime.
add_compile_definitions(JES_PACKAGED_BWRAP="${JES_BWRAP_EXECUTABLE}")

set(JES_CURL_EXECUTABLE "/usr/bin/curl" CACHE FILEPATH "Trusted curl executable for the localhost brokers")
if(NOT IS_ABSOLUTE "${JES_CURL_EXECUTABLE}")
    message(FATAL_ERROR "JES_CURL_EXECUTABLE must be absolute")
endif()
add_compile_definitions(JES_PACKAGED_CURL="${JES_CURL_EXECUTABLE}")

set(JES_ASSET_DIR "${CMAKE_INSTALL_DATADIR}/my-widget")
set(JES_LICENSE_DIR "${CMAKE_INSTALL_DATADIR}/licenses/jes-shell")
# A raw checkout can run the build using the same relative resource layout.
set(JES_BUILD_ASSETS "${PROJECT_BINARY_DIR}/share/my-widget")
file(MAKE_DIRECTORY "${JES_BUILD_ASSETS}/scripts" "${JES_BUILD_ASSETS}/shaders"
    "${JES_BUILD_ASSETS}/launcher-icons")

# ── Зависимости ───────────────────────────────────────────────
find_package(vw CONFIG REQUIRED)
find_program(GLSLC glslc REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse)
pkg_check_modules(LIBNM REQUIRED IMPORTED_TARGET libnm)
pkg_check_modules(SDBUS REQUIRED IMPORTED_TARGET sdbus-c++)
pkg_check_modules(XKBREGISTRY QUIET IMPORTED_TARGET xkbregistry)
find_package(Threads REQUIRED)
find_package(Fontconfig REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(tomlplusplus REQUIRED)


# Keep the native tables derived from the exact recipe also read by the Lab.
set(dycon_transport_input "${CMAKE_CURRENT_SOURCE_DIR}/dycon/recipes/transport.json")
set(dycon_transport_gen "${CMAKE_CURRENT_SOURCE_DIR}/dycon/recipes/generate_transport.cmake")
set(dycon_transport_header "${CMAKE_CURRENT_SOURCE_DIR}/dycon/transport_recipe.hpp")
set(dycon_transport_check "${CMAKE_CURRENT_BINARY_DIR}/dycon-transport-recipe-check.hpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${dycon_transport_input}" "${dycon_transport_gen}" "${dycon_transport_header}")
execute_process(COMMAND "${CMAKE_COMMAND}" "-DDYCON_IN=${dycon_transport_input}"
    "-DDYCON_OUT=${dycon_transport_check}" -P "${dycon_transport_gen}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${dycon_transport_header}"
    "${dycon_transport_check}" RESULT_VARIABLE dycon_transport_mismatch)
if(dycon_transport_mismatch)
    message(FATAL_ERROR "Dycon transport tables are stale; regenerate transport_recipe.hpp from transport.json")
endif()

set(dycon_clock_input "${CMAKE_CURRENT_SOURCE_DIR}/dycon/recipes/clock-calendar.json")
set(dycon_clock_gen "${CMAKE_CURRENT_SOURCE_DIR}/dycon/recipes/generate_clock.cmake")
set(dycon_clock_header "${CMAKE_CURRENT_SOURCE_DIR}/dycon/clock_recipe.hpp")
set(dycon_clock_check "${CMAKE_CURRENT_BINARY_DIR}/dycon-clock-recipe-check.hpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${dycon_clock_input}" "${dycon_clock_gen}" "${dycon_clock_header}")
execute_process(COMMAND "${CMAKE_COMMAND}" "-DDYCON_IN=${dycon_clock_input}"
    "-DDYCON_OUT=${dycon_clock_check}" -P "${dycon_clock_gen}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${dycon_clock_header}"
    "${dycon_clock_check}" RESULT_VARIABLE dycon_clock_mismatch)
if(dycon_clock_mismatch)
    message(FATAL_ERROR "Dycon clock tables are stale; regenerate clock_recipe.hpp from clock-calendar.json")
endif()

set(dycon_volume_input "${CMAKE_CURRENT_SOURCE_DIR}/dycon/recipes/volume.json")
set(dycon_volume_gen "${CMAKE_CURRENT_SOURCE_DIR}/dycon/recipes/generate_volume.cmake")
set(dycon_volume_header "${CMAKE_CURRENT_SOURCE_DIR}/dycon/volume_recipe.hpp")
set(dycon_volume_check "${CMAKE_CURRENT_BINARY_DIR}/dycon-volume-recipe-check.hpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${dycon_volume_input}" "${dycon_volume_gen}" "${dycon_volume_header}")
execute_process(COMMAND "${CMAKE_COMMAND}" "-DDYCON_IN=${dycon_volume_input}"
    "-DDYCON_OUT=${dycon_volume_check}" -P "${dycon_volume_gen}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${dycon_volume_header}"
    "${dycon_volume_check}" RESULT_VARIABLE dycon_volume_mismatch)
if(dycon_volume_mismatch)
    message(FATAL_ERROR "Dycon volume tables are stale; regenerate volume_recipe.hpp from volume.json")
endif()

# One engine library shared by the shell and the wallpaper indexer.
add_library(jes_tengine STATIC jes_lib/spectralium_tengine.cpp)

# ── 1. Библиотека JES ─────────────────────────────────────────
add_library(jes_lib STATIC
    jes_lib/jes_bundled_fonts.cpp
    jes_lib/jes_components.cpp
    jes_lib/jes_dycon.cpp
    dycon/widget.cpp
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
    vw::core
    vw::applications
    vw::notifications
    vw::upower
    Threads::Threads
    Fontconfig::Fontconfig
    nlohmann_json::nlohmann_json
)

if(JES_BUNDLE_VW_SHADERC)
    get_target_property(vw_includes vw::core INTERFACE_INCLUDE_DIRECTORIES)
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


add_library(jes_keyboard_layout STATIC bar/keyboard_layout.cpp)
target_include_directories(jes_keyboard_layout PUBLIC .)
if(TARGET PkgConfig::XKBREGISTRY)
    target_compile_definitions(jes_keyboard_layout PUBLIC JES_HAVE_XKBREGISTRY=1)
    target_link_libraries(jes_keyboard_layout PRIVATE PkgConfig::XKBREGISTRY)
else()
    message(STATUS "xkbregistry not found: using the compositor layout label verbatim")
endif()

# ── 2. Facet ─────────────────────────────────────────────────
facet_register_module(
    NAME "JES.spectralium"
    HEADER "jes_components.hpp"
)
facet_register_module(
    NAME "JES.bar_power"
    HEADER "bar/settings_button.hpp"
)

facet_register_module(
    NAME "JES.bar_window"
    HEADER "bar/active_window.hpp"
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
    app/config.cpp
    app/settings.cpp
    app/actions.cpp
    app/btime_presentation.cpp
    bar/snapshot.cpp
    bar/presentation.cpp
    bar/popup_presentation.cpp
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
    jes_tengine
    jes_keyboard_layout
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
target_link_libraries(jes-theme-index PRIVATE jes_tengine nlohmann_json::nlohmann_json)

# The native worker is deliberately a separate executable, with no VW or JES library.
add_executable(jes-plugin-host plugin_host/main.cpp)
add_executable(jes-facet-runner plugin_host/mvp_facet.cpp)
target_include_directories(jes-facet-runner PRIVATE .)
target_link_libraries(jes-facet-runner PRIVATE jes_lib vw::facet nlohmann_json::nlohmann_json)
target_link_libraries(jes-plugin-host PRIVATE ${CMAKE_DL_LIBS})
configure_file(plugin_host/jes-native-build "${PROJECT_BINARY_DIR}/jes-native-build" COPYONLY)
configure_file(plugin_host/jes-native-panel.h "${PROJECT_BINARY_DIR}/jes-native-panel.h" COPYONLY)
install(PROGRAMS plugin_host/jes-native-build DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES plugin_host/jes-native-panel.h DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/jes")

install(TARGETS jes-daemon jes-ipc jes-theme-index jes-plugin-host jes-facet-runner
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

set(JES_RELEASE_VERSION "" CACHE STRING "Version label for a tagged JES installation")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/jes-cli")
file(READ jes-cli jes_cli)
set(JES_CLI_VERSION_PATTERN "echo \"v([0-9]+[.][0-9]+[.][0-9]+)\"")
string(REGEX MATCH "${JES_CLI_VERSION_PATTERN}" JES_CLI_VERSION_MATCH "${jes_cli}")
if(NOT JES_CLI_VERSION_MATCH)
    message(FATAL_ERROR "Could not read the CalVer from jes-cli")
endif()
set(JES_INSTALLED_CALVER "${CMAKE_MATCH_1}")
if(JES_RELEASE_VERSION)
    if(NOT JES_RELEASE_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
        message(FATAL_ERROR "Invalid JES_RELEASE_VERSION: ${JES_RELEASE_VERSION}")
    endif()
    # Keep the source CLI runnable; stamp only the staged copy for release builds.
    set(JES_INSTALLED_CALVER "${JES_RELEASE_VERSION}")
    string(REGEX REPLACE "${JES_CLI_VERSION_PATTERN}" "echo \"v${JES_INSTALLED_CALVER}\""
        jes_cli "${jes_cli}")
    file(WRITE "${PROJECT_BINARY_DIR}/jes-cli" "${jes_cli}")
    install(PROGRAMS "${PROJECT_BINARY_DIR}/jes-cli" DESTINATION "${CMAKE_INSTALL_BINDIR}")
else()
    install(PROGRAMS jes-cli DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
target_compile_definitions(jes-daemon PRIVATE JES_INSTALLED_CALVER="${JES_INSTALLED_CALVER}")
foreach(config config.toml wallpaper.toml plugins.toml)
    configure_file("config-defaults/${config}" "${JES_BUILD_ASSETS}/config-defaults/${config}" COPYONLY)
    install(FILES "config-defaults/${config}" DESTINATION "${JES_ASSET_DIR}/config-defaults")
endforeach()
install(FILES completions/jes-cli.bash
    DESTINATION "${CMAKE_INSTALL_DATADIR}/bash-completion/completions"
    RENAME jes-cli
)
install(FILES completions/_jes-cli
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zsh/site-functions")
install(FILES completions/jes-cli.fish
    DESTINATION "${CMAKE_INSTALL_DATADIR}/fish/vendor_completions.d")

# Package the same scripts, native helpers and assets on every distro.
# Deliberately exclude accidental text files and checked-in ELF artifacts.
set(JES_SCRIPT_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/scripts")
# Explicit runtime allowlist: dropping a local script here does not ship it.
set(JES_SCRIPTS
    brightness.sh
    fetch.sh
    jes_secrets.py
    phone.sh
    plugin_api.sh
    plugin_list.sh
    plugin_list_Jwindow.sh
    plugin_list_center.sh
    plugin_list_launcher.sh
    plugin_list_osd.sh
    plugin_bundle.py
    weather_fetch.py
    weather_wid.sh
    wm-connect-driftwm.sh
    wm-connect-hypr.sh
    wm-connect-niri.sh
    wm-connect-sway.sh
    wm-connect-zwwm.sh
)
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

# Native helper executables preserve the established CLI and JSON streams.
# Keep their install names so the daemon/panels do not need a routing change.
function(jes_add_native_helper name)
    add_executable(jes-helper-${name} helpers/native/${name}.cpp)
    set_target_properties(jes-helper-${name} PROPERTIES
        OUTPUT_NAME "${name}"
        RUNTIME_OUTPUT_DIRECTORY "${JES_BUILD_ASSETS}/scripts")
    target_link_libraries(jes-helper-${name} PRIVATE nlohmann_json::nlohmann_json Threads::Threads ${ARGN})
    install(TARGETS jes-helper-${name} RUNTIME DESTINATION "${JES_ASSET_DIR}/scripts")
endfunction()
jes_add_native_helper(audio PkgConfig::PULSE)
jes_add_native_helper(bluetooth PkgConfig::SDBUS)
jes_add_native_helper(cal)
jes_add_native_helper(music PkgConfig::SDBUS)
jes_add_native_helper(network PkgConfig::LIBNM)
if(SDBUS_VERSION VERSION_GREATER_EQUAL "2")
    target_compile_definitions(jes-helper-bluetooth PRIVATE JES_SDBUS_CPP_V2=1)
    target_compile_definitions(jes-helper-music PRIVATE JES_SDBUS_CPP_V2=1)
endif()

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
install(FILES dycon/reference/rotate-cw.svg dycon/reference/UPSTREAM launch/icons/LICENSE
    DESTINATION "${JES_LICENSE_DIR}/dycon/lucide")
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
add_executable(jes-runtime-dycon-test EXCLUDE_FROM_ALL jes_lib/runtime_dycon_test.cpp)
target_link_libraries(jes-runtime-dycon-test PRIVATE jes_lib jes_keyboard_layout vw::facet tomlplusplus::tomlplusplus Fontconfig::Fontconfig)
add_custom_target(check-runtime-dycon
    COMMAND jes-runtime-dycon-test "${PROJECT_SOURCE_DIR}/examples/dycon-preview" "${JES_BUILD_ASSETS}/fonts"
    VERBATIM
    DEPENDS jes-runtime-dycon-test
)
add_executable(jes-facet-layout-test EXCLUDE_FROM_ALL jes_lib/mvp_facet_layout_test.cpp)
target_link_libraries(jes-facet-layout-test PRIVATE jes_lib vw::facet)
add_custom_target(check-facet-layout COMMAND jes-facet-layout-test DEPENDS jes-facet-layout-test)
add_dependencies(verify-plugin-center check-runtime-dycon check-facet-layout)


add_executable(jes-external-addons-test EXCLUDE_FROM_ALL jes_lib/external_addons_test.cpp)
target_link_libraries(jes-external-addons-test PRIVATE jes_lib vw::facet)

target_link_libraries(jes-daemon PRIVATE ${CMAKE_DL_LIBS})
set(JES_SYSTEMD_LIBRARY "" CACHE FILEPATH "Optional runtime path to libsystemd")
if(JES_SYSTEMD_LIBRARY)
    target_compile_definitions(jes-daemon PRIVATE JES_SYSTEMD_LIBRARY="${JES_SYSTEMD_LIBRARY}")
endif()

# Keep original Lucide SVGs and the license reproducible; runtime uses
# the white-spectrum copies so recoloring doesn't invalidate the raster cache.
file(COPY launch/icons/tintable/ DESTINATION "${JES_BUILD_ASSETS}/launcher-icons")
install(DIRECTORY launch/icons/tintable/ DESTINATION "${JES_ASSET_DIR}/launcher-icons")
install(FILES launch/icons/LICENSE launch/icons/UPSTREAM-REVISION DESTINATION "${JES_ASSET_DIR}/launcher-icons")

# Opt-in Facet example; installing JES does not activate or copy it to a profile.
set(JES_DYCON_GALLERY "${PROJECT_SOURCE_DIR}/examples/show-dycon-icons")
set(JES_DYCON_GALLERY_BUNDLE "${PROJECT_BINARY_DIR}/show-dycon-icons.jes.pb")
add_custom_command(OUTPUT "${JES_DYCON_GALLERY_BUNDLE}"
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${JES_DYCON_GALLERY_BUNDLE}" --format=zip --
        manifest.json addon.plugin.json entry.facet README.md
    WORKING_DIRECTORY "${JES_DYCON_GALLERY}"
    DEPENDS "${JES_DYCON_GALLERY}/manifest.json" "${JES_DYCON_GALLERY}/addon.plugin.json"
        "${JES_DYCON_GALLERY}/entry.facet" "${JES_DYCON_GALLERY}/README.md"
    VERBATIM)
add_custom_target(jes-dycon-gallery ALL DEPENDS "${JES_DYCON_GALLERY_BUNDLE}")
install(FILES "${JES_DYCON_GALLERY_BUNDLE}" DESTINATION "${JES_ASSET_DIR}/examples")

# Explicit targets: the input fixture creates only a private Unix socket.
add_executable(jes-plugin-popup-input-test EXCLUDE_FROM_ALL bar/plugin_popup_input_test.cpp)
target_link_libraries(jes-plugin-popup-input-test PRIVATE nlohmann_json::nlohmann_json)
add_custom_target(check-plugin-popup-input COMMAND jes-plugin-popup-input-test
    DEPENDS jes-plugin-popup-input-test)
add_executable(jes-plugin-popup-icon-test EXCLUDE_FROM_ALL bar/plugin_popup_icon_test.cpp)
target_include_directories(jes-plugin-popup-icon-test PRIVATE .)
target_link_libraries(jes-plugin-popup-icon-test PRIVATE vw::facet nlohmann_json::nlohmann_json)
add_custom_target(check-plugin-popup-icon COMMAND jes-plugin-popup-icon-test
    DEPENDS jes-plugin-popup-icon-test)

# No compositor, GPU or Nerd Font is required for the Dycon vector tests.
add_executable(jes-dycon-test EXCLUDE_FROM_ALL dycon/dycon_test.cpp)
target_include_directories(jes-dycon-test PRIVATE .)
add_custom_target(check-dycon
    COMMAND jes-dycon-test
    DEPENDS jes-dycon-test
)

add_executable(jes-config-diagnostics-test EXCLUDE_FROM_ALL app/config_diagnostics_test.cpp)
target_include_directories(jes-config-diagnostics-test PRIVATE .)
target_link_libraries(jes-config-diagnostics-test PRIVATE tomlplusplus::tomlplusplus nlohmann_json::nlohmann_json)
add_custom_target(check-config-diagnostics COMMAND jes-config-diagnostics-test
    DEPENDS jes-config-diagnostics-test)

# Exercise archive discovery through the real bar and add-on loaders.
add_executable(jes-plugin-bundle-test EXCLUDE_FROM_ALL jes_lib/plugin_bundle_test.cpp)
target_link_libraries(jes-plugin-bundle-test PRIVATE jes_lib vw::facet tomlplusplus::tomlplusplus)
add_custom_target(check-plugin-bundles
    COMMAND python3 -B "${CMAKE_CURRENT_SOURCE_DIR}/jes_lib/plugin_bundle_test.py"
            "$<TARGET_FILE:jes-plugin-bundle-test>" "${CMAKE_CURRENT_SOURCE_DIR}/scripts"
    DEPENDS jes-plugin-bundle-test)
