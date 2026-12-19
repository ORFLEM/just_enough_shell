Name: jes-shell
Version: 0.1.0
Release: alt1
Summary: Just Enough Shell for Wayland (native VW/Facet)
License: BSD-3-Clause AND BSD-2-Clause AND ISC AND MIT AND OFL-1.1
Group: Graphical desktop/Other
Url: https://github.com/ORFLEM/just_enough_shell
Source0: %name-%version.tar.xz
ExclusiveArch: x86_64

BuildRequires: cmake gcc-c++ ninja-build pkg-config binutils
BuildRequires: pkgconfig(libpulse) pkgconfig(libnm) pkgconfig(sdbus-c++)
BuildRequires: /usr/bin/glslc nlohmann-json-devel libtomlplusplus-devel fontconfig-devel xkeyboard-config
%if ! 0%{?jes_bundled_vw}
BuildRequires: vw-devel
%endif

Requires: bash cava dbus ffmpeg /usr/bin/glslc jq mesa-vulkan-drivers pulseaudio-utils python3 unzip wl-clipboard zip xkeyboard-config

%description
Just Enough Shell for Wayland, rendered by VW/Facet.

%prep
%setup -q

%build
packaging/common/build-vw.sh configure build
packaging/common/build-vw.sh build build

%install
packaging/common/build-vw.sh install build "%buildroot"
packaging/alt/relocate-elf.sh "%buildroot" "%{_libexecdir}"
JES_RPM_LEGACY_LICENSE=1 packaging/common/rpm-manifest.sh "%buildroot" > jes-files

%files -f jes-files
