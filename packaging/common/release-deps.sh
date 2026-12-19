#!/bin/sh
# Starts even on minimal images that lack bash.
set -eu
case "$1" in
    debian)
        export DEBIAN_FRONTEND=noninteractive
        apt-get update
        apt-get install -y --no-install-recommends \
          build-essential clang bash cmake ninja-build pkg-config curl ca-certificates jq patch xz-utils \
          debhelper dpkg-dev glslc nlohmann-json3-dev libtomlplusplus-dev \
          libvulkan-dev libpam0g-dev libcairo2-dev libfreetype-dev libfontconfig-dev \
          libharfbuzz-dev libpipewire-0.3-dev libxkbcommon-dev libxkbregistry-dev libpulse-dev libnm-dev libsdbus-c++-dev
        ;;
    fedora)
        dnf install -y --setopt=install_weak_deps=False \
          bash clang gcc-c++ cmake ninja-build pkgconf-pkg-config curl ca-certificates jq patch xz \
          make binutils rpm-build util-linux redhat-rpm-config glslc json-devel tomlplusplus-devel \
          vulkan-loader-devel vulkan-headers pam-devel cairo-devel freetype-devel fontconfig-devel \
          harfbuzz-devel pipewire-devel libxkbcommon-devel pulseaudio-libs-devel NetworkManager-libnm-devel sdbus-cpp-devel
        ;;
    alt)
        apt-get update
        apt-get install -y \
          bash clang gcc-c++ cmake ninja-build pkg-config curl ca-certificates jq patch xz \
          make binutils rpm-build rpm-build-python3 util-linux glslc nlohmann-json-devel libtomlplusplus-devel \
          libvulkan-devel libpam-devel libcairo-devel libfreetype-devel fontconfig-devel \
          libharfbuzz-devel pipewire-libs-devel libxkbcommon-devel libpulseaudio-devel libnm-devel libsdbus-cpp-devel xkeyboard-config
        ;;
    arch)
        pacman -Syu --noconfirm --needed \
          base-devel clang cmake ninja pkgconf curl ca-certificates jq patch xz \
          shaderc nlohmann-json tomlplusplus vulkan-headers vulkan-icd-loader pam \
          cairo freetype2 fontconfig harfbuzz libpipewire libxkbcommon libpulse libnm sdbus-cpp
        ;;
    void)
        xbps-install -Suy xbps
        xbps-install -Suy
        xbps-install -y bash clang gcc cmake ninja pkgconf curl ca-certificates jq patch xz tar binutils findutils git gzip make \
          linux-headers json-c++ tomlplusplus-devel shaderc Vulkan-Headers vulkan-loader-devel pam-devel \
          cairo-devel freetype-devel fontconfig-devel harfbuzz-devel pipewire-devel libxkbcommon-devel libxml2-devel pulseaudio-devel NetworkManager-devel sdbus-c++-devel
        pkg-config --print-errors --exists xkbregistry
        ;;
    *) exit 2;;
esac
