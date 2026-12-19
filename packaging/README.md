# Native JES VW packages

**One payload:** the root CMake entry point delegates to `src/CMakeLists.txt`, which builds and installs the native shell (`jes-daemon`), standalone locker, CLI, theme indexer,
IPC client, native C++ runtime helpers, scripts, compiled shaders, icons, fonts and licenses.
The default Mononoki Nerd Font Propo (text and icon glyphs) is bundled under
SIL OFL 1.1 along with Faux Hanamin for Btime. JES registers these fonts in
its own processes. No system font setup
or cache refresh is required. Custom font families still use the host's fonts.
Nix runs its CMake hooks; the Arch, Fedora, ALT, Debian/Ubuntu and Void
adapters all run `packaging/common/build-vw.sh`. RPM ownership is generated from CMake's
staged installation rather than copied into each spec. Nix has private wrappers
for locating its runtime dependencies; those are not a second application
payload. Version `0.1.0` in package metadata is a packaging revision, not the
JES rolling-release label, Spectralium release, or plugin API version.

## Build prerequisites

The Nix flake uses the upstream VW revision pinned in `flake.nix`, including
the previously downstream Facet/Wayland fixes. Non-Nix builds should use the
same revision to build the Facet SDK. JES deliberately configures VW with
`-DVW_ENABLE_SOFTWARE_FALLBACK=ON` even though upstream VW defaults to off.
The Nix package supplies lavapipe when the host does not expose it. Non-Nix
packages should enable the same flag in VW and install a software Vulkan
driver. JES still prefers an eligible GPU.

Package that SDK as `vw` on Arch, a provider of `cmake(vw)` on Fedora,
`vw-devel` on ALT, or `libvw-dev` on Debian/Ubuntu, or pass its prefix
using `CMAKE_PREFIX_PATH` for a manual build. If linking VW shared,
provide its runtime library and shlibs metadata too. The JES CMake build
does not fetch an SDK or enable a locker for the user.

All builds need the compiler and libraries required by the VW SDK, CMake 3.25
or later, Ninja, glslc, and development packages for libpulse, libnm and sdbus-c++
(the SDK may require newer versions). These are linked by the native helpers.
No Go toolchain, QuickShell, Qt, QML build or
packed QuickShell config is involved. No package enables a session service,
changes user files, or overwrites the lock screen configuration.

## Build and stage the same payload locally

```sh
nix build
# For offline diagnostics, point the input at the same clean, unpatched upstream source:
nix build --override-input vw "path:/absolute/path/to/unpatched-pinned-vw"

# With the matching VW SDK installed (or provided via CMAKE_PREFIX_PATH):
packaging/common/build-vw.sh configure build
packaging/common/build-vw.sh build build
packaging/common/build-vw.sh install build /absolute/path/to/stage
```

For installers using a tarball, run
`SOURCE_DATE_EPOCH=<release-commit-timestamp> packaging/common/source-archive.sh /absolute/path/jes-shell-0.1.0.tar.xz`.
Put the same archive beside the Arch PKGBUILD (`makepkg`), or in the RPM
builder's source directory and use the matching spec with `rpmbuild -ba`.
Replace the Arch development `SKIP` checksum with the real release checksum
before public distribution. For Debian/Ubuntu, extract the archive, copy
`packaging/debian` to the extracted tree's top-level `debian/`, and use
`dpkg-buildpackage -us -uc -b` in a matching distro build environment. For a
Debian source package, provide the same archive in the parent directory as
`jes-shell_0.1.0.orig.tar.xz`. Do not repackage Nix ELF files for other distros.

## GitHub releases

`.github/workflows/release.yml` builds native x86_64 packages in their target
distributions: Debian sid (.deb), Fedora and ALT Sisyphus (.rpm), Arch Linux
(.pkg.tar.zst) and Void glibc (.xbps). Binary compatibility follows the build
image; this does not promise that the Debian sid artifact works on old Debians
or Ubuntu releases. Use the existing source adapter to build for those systems.

The package jobs bootstrap VW/Facet from the exact revisions in `flake.lock`,
with software Vulkan fallback enabled. They statically link the private SDK;
only the private shader compiler and its header are included at runtime.
Tags use `vX.Y.Z` (revision 1) or `vX.Y.Z-N` (positive package revision).
For example, `v14.12.2026-2` builds version `14.12.2026`, revision `2`,
and still publishes to the unchanged Git tag.
Before tagging, push the reviewed commit to `release-check/vX.Y.Z[-N]` and
check that all five jobs produce artifacts. That branch builds the same native
version and revision without touching releases. A manual branch run accepts
`X.Y.Z` or `X.Y.Z-N` and also only builds artifacts.
A tag run attaches packages to the matching release, or creates a draft if it does
not exist yet; review the draft before publishing. Release assets are not
overwritten. Nix remains available via the flake.

To build Void inside its glibc environment after installing the dependencies:

```sh
JES_PACKAGE_VERSION=14.12.2026 packaging/void/package.sh /absolute/path/artifacts
xbps-rindex -a /absolute/path/artifacts/*.xbps
sudo xbps-install -R /absolute/path/artifacts jes-shell
```

## NixOS integration and Nixpkgs handoff

The flake exports one package as both `packages.x86_64-linux.jes-shell` and
`packages.x86_64-linux.default`. Use its `nixosModules.default` with
`programs.jes.enable = true` for a system installation that does not start
JES. Alternatively, import `overlays.default` to use `pkgs.jes-shell`
as an ordinary package. Both routes use the locked JES package with software
Vulkan fallback; `programs.jes.package` can override it.

`packaging/nix/package.nix` is the CMake derivation used by the flake. It
does not import a flake or fetch sources and accepts explicit `src`,
`version`, and `vw-static-facet` inputs. For a future Nixpkgs submission:

1. Expose a Nixpkgs-compatible VW/Facet build and its zwwm protocol sources.
   Use the pinned VW version or newer with the required APIs. The JES package
   builds a private VW SDK with fallback enabled without changing other apps.
2. Adapt the derivation to `pkgs/by-name/je/jes-shell/package.nix`, replacing
   the source inputs with `fetchFromGitHub` for the reviewed release and its
   fixed hash. Keep the existing CMake install payload; do not copy binaries
   from the flake or import `builtins.getFlake` from the package expression.
3. Add a willing package maintainer to `meta.maintainers`, verify the package
   on the target Nixpkgs branch and keep platforms limited to what was tested.
   Use `jes-cli --help` and `--version` as a smoke test, then test native
   launch and screen locking in an isolated Wayland session.
4. Submit the package separately from any NixOS-module proposal. A module is
   not needed for `pkgs.jes-shell` to be installed.

See [Nixpkgs package contributions](https://github.com/NixOS/nixpkgs/blob/master/pkgs/README.md).
