{
  lib,
  clangStdenv,
  cmake,
  ninja,
  pkg-config,
  makeWrapper,
  fontconfig,
  mesa,
  shaderc,
  vw-static-facet,
  nlohmann_json,
  tomlplusplus,
  cava,
  sdbus-cpp,
  systemd,
  coreutils,
  findutils,
  gawk,
  gnugrep,
  gnused,
  jq,
  zip,
  unzip,
  ffmpeg,
  pamixer,
  pulseaudio,
  libpulseaudio,
  libxkbcommon,
  networkmanager,
  glib,
  dbus,
  python3,
  grim,
  wl-clipboard,
  pipewire,
  brightnessctl,
  ddcutil,
  version,
  src,
}:

clangStdenv.mkDerivation {
  pname = "jes-shell";
  inherit version src;

  nativeBuildInputs = [
    cmake
    ninja
    pkg-config
    makeWrapper
    shaderc
  ];

  buildInputs = [
    fontconfig
    vw-static-facet
    nlohmann_json
    tomlplusplus
    cava
    sdbus-cpp
    libpulseaudio
    libxkbcommon
    glib
    (lib.getDev networkmanager)
    (lib.getLib networkmanager)
  ];

  cmakeFlags = [ "-DJES_BUILD_LOCKSCREEN=ON" "-DJES_SYSTEMD_LIBRARY=${lib.getLib systemd}/lib/libsystemd.so.0" ];

  postFixup = ''
    wrapProgram "$out/bin/jes-cli" --prefix PATH : ${
      lib.makeBinPath [ coreutils findutils gawk gnugrep gnused jq zip unzip python3 ]
    }
    wrapProgram "$out/bin/jes-lock" --prefix PATH : ${lib.makeBinPath [ ffmpeg ]} --run 'if [ ! -r /run/opengl-driver/share/vulkan/icd.d/lvp_icd.x86_64.json ]; then export VK_ADD_DRIVER_FILES="''${VK_ADD_DRIVER_FILES:+$VK_ADD_DRIVER_FILES:}${mesa}/share/vulkan/icd.d/lvp_icd.x86_64.json"; fi'
    wrapProgram "$out/bin/jes-theme-index" --prefix PATH : ${lib.makeBinPath [ ffmpeg ]}
    wrapProgram "$out/bin/jes-daemon" \
      --run 'if [ ! -r /run/opengl-driver/share/vulkan/icd.d/lvp_icd.x86_64.json ]; then export VK_ADD_DRIVER_FILES="''${VK_ADD_DRIVER_FILES:+$VK_ADD_DRIVER_FILES:}${mesa}/share/vulkan/icd.d/lvp_icd.x86_64.json"; fi' \
      --set VW_GLSLC "${lib.getBin shaderc}/bin/glslc" \
      --prefix PATH : ${
        lib.makeBinPath [
          coreutils jq cava shaderc pamixer pulseaudio dbus ffmpeg python3 grim
          wl-clipboard pipewire brightnessctl ddcutil
        ]
      }
  '';

  meta = {
    description = "Desktop shell for Wayland compositors";
    homepage = "https://github.com/ORFLEM/just_enough_shell";
    license = with lib.licenses; [ bsd3 ofl isc ];
    mainProgram = "jes-cli";
    platforms = [ "x86_64-linux" ];
  };
}
