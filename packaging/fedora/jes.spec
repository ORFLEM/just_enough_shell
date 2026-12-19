Name:           jes-shell
Version:        0.1.0
Release:        1%{?dist}
Summary:        Just Enough Shell for Wayland (native VW/Facet)
License:        BSD-3-Clause AND BSD-2-Clause AND ISC AND MIT AND OFL-1.1
URL:            https://github.com/ORFLEM/just_enough_shell
Source0:        %{name}-%{version}.tar.xz
ExclusiveArch:  x86_64

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  pkgconfig(libpulse)
BuildRequires:  pkgconfig(libnm)
BuildRequires:  pkgconfig(sdbus-c++)
BuildRequires:  ninja-build
BuildRequires:  pkgconf-pkg-config
BuildRequires:  glslc
BuildRequires:  json-devel
BuildRequires:  tomlplusplus-devel
BuildRequires:  fontconfig-devel
BuildRequires:  pkgconfig(xkbregistry)
%if ! 0%{?jes_bundled_vw}
BuildRequires:  cmake(vw)
%endif

Requires:       bash
Requires:       cava
Requires:       dbus
Requires:       ffmpeg-free
Requires:       glslc
Requires:       jq
Requires:       mesa-vulkan-drivers
Requires:       pulseaudio-utils
Requires:       python3
Requires:       unzip
Requires:       wl-clipboard
Requires:       zip
Recommends:     bluez
Recommends:     brightnessctl
Recommends:     ddcutil
Recommends:     grim
Recommends:     NetworkManager

%description
Just Enough Shell for Wayland, rendered by VW/Facet.

%prep
%autosetup

%build
packaging/common/build-vw.sh configure build
packaging/common/build-vw.sh build build

%install
packaging/common/build-vw.sh install build "%{buildroot}"
packaging/common/rpm-manifest.sh "%{buildroot}" > jes-files

%files -f jes-files
