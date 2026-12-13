Name: jes-shell
Version: 0.1.0
Release: alt1
Summary: Just Enough Shell for Wayland (native VW/Facet)
License: BSD-3-Clause AND BSD-2-Clause AND ISC AND MIT AND OFL-1.1
Group: Graphical desktop/Other
Url: https://github.com/ORFLEM/just_enough_shell
Source0: %name-%version.tar.xz
ExclusiveArch: x86_64

BuildRequires: cmake gcc-c++ golang ninja-build pkg-config
BuildRequires: /usr/bin/glslc nlohmann-json-devel libtomlplusplus-devel fontconfig-devel vw-devel

Requires: bash cava dbus ffmpeg /usr/bin/glslc jq pulseaudio-utils python3 unzip wl-clipboard zip

%description
Just Enough Shell for Wayland, rendered by VW/Facet.

%prep
%setup -q

%build
packaging/common/build-vw.sh configure build
packaging/common/build-vw.sh build build

%install
packaging/common/build-vw.sh install build "%buildroot"
packaging/common/rpm-manifest.sh "%buildroot" > jes-files

%files -f jes-files
