#!/usr/bin/env bash
# Run after build dependencies have been installed, inside a target distro.
set -euo pipefail
[[ $# == 2 && "$2" == /* ]] || { echo "Usage: $0 debian|fedora|alt|arch /absolute/output" >&2; exit 2; }
target=$1
out=$2
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)
version=${JES_PACKAGE_VERSION:?}
revision=${JES_PACKAGE_REVISION:-1}
if [[ ! "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ || ! "$revision" =~ ^[1-9][0-9]*$ ]]; then
    echo "Invalid JES_PACKAGE_VERSION or JES_PACKAGE_REVISION" >&2
    exit 2
fi
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
chmod 755 "$work"
mkdir -p "$out" "$work/src"
export CC=clang CXX=clang++ JES_BUNDLED_VW=1
export CMAKE_PREFIX_PATH
CMAKE_PREFIX_PATH=$(bash "$root/packaging/common/bootstrap-vw.sh" "$work/vw-sdk")
archive="$work/jes-shell-$version.tar.xz"
bash "$root/packaging/common/source-archive.sh" "$archive"

case "$target" in
    debian)
        tar -xf "$archive" -C "$work/src"
        cd "$work/src/jes-shell-$version"
        cp -a packaging/debian ./debian
        # The private SDK was built above; normal source packages still
        # advertise libvw-dev for builds against a distro-provided SDK.
        sed -i 's/, libvw-dev$//' debian/control
        sed -i "1s/(0\.1\.0-1)/($version-$revision)/" debian/changelog
        dpkg-buildpackage -us -uc -b
        find "$work/src" -maxdepth 1 -name '*.deb' ! -name '*-dbgsym_*' -exec cp -t "$out" -- {} +
        ;;
    fedora|alt)
        top=$work/rpmbuild
        mkdir -p "$top"/{SOURCES,SPECS}
        cp "$archive" "$top/SOURCES/"
        if [[ "$target" == alt ]]; then
            spec="$root/packaging/alt/jes-shell.spec"
            rpm_release="alt$revision"
        else
            spec="$root/packaging/fedora/jes.spec"
            rpm_release="$revision%{?dist}"
        fi
        sed -E -e "s/^(Version:[[:space:]]*)0\\.1\\.0/\\1$version/" \
            -e "s/^(Release:[[:space:]]*).*/\\1$rpm_release/" \
            "$spec" > "$top/SPECS/jes-shell.spec"
        id jesbuild >/dev/null 2>&1 || useradd -m jesbuild
        chown -R jesbuild:jesbuild "$top"
        runuser -u jesbuild -- env CC="$CC" CXX="$CXX" CMAKE_PREFIX_PATH="$CMAKE_PREFIX_PATH" \
            JES_BUNDLED_VW=1 JES_PACKAGE_VERSION="$version" CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-2}" \
            SOURCE_DATE_EPOCH="$SOURCE_DATE_EPOCH" rpmbuild -ba --define "_topdir $top" \
            --define "jes_bundled_vw 1" "$top/SPECS/jes-shell.spec"
        find "$top/RPMS" "$top/SRPMS" -name '*.rpm' ! -name '*debuginfo*' ! -name '*debugsource*' -exec cp -t "$out" -- {} +
        ;;
    arch)
        cd "$work/src"
        cp "$archive" .
        sed -E -e "s/^pkgver=0\\.1\\.0$/pkgver=$version/" \
            -e "s/^pkgrel=1$/pkgrel=$revision/" \
            "$root/packaging/arch/PKGBUILD" > PKGBUILD
        checksum=$(sha256sum "$(basename "$archive")" | cut -d ' ' -f1)
        sed -i "s/sha256sums=('SKIP')/sha256sums=('$checksum')/" PKGBUILD
        id jesbuild >/dev/null 2>&1 || useradd -m jesbuild
        chown -R jesbuild:jesbuild "$work/src"
        runuser -u jesbuild -- env CC="$CC" CXX="$CXX" CMAKE_PREFIX_PATH="$CMAKE_PREFIX_PATH" \
            JES_BUNDLED_VW=1 JES_PACKAGE_VERSION="$version" CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-2}" \
            SOURCE_DATE_EPOCH="$SOURCE_DATE_EPOCH" makepkg --noconfirm --nodeps
        find "$work/src" -maxdepth 1 -name '*.pkg.tar.zst' ! -name '*-debug-*' -exec cp -t "$out" -- {} +
        ;;
    *) echo "Unsupported target: $target" >&2; exit 2;;
esac
compgen -G "$out/*" >/dev/null || { echo "No package produced" >&2; exit 1; }
