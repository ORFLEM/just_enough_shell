{
  description = "Just Enough Shell for Wayland";

  inputs.vw.url = "github:binarylinuxx/vw/4263888dbcbd6cca513be9c6957e691f73bda43b";
  inputs.vw.inputs.nixpkgs.follows = "nixpkgs";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.11";

  outputs = { self, vw, nixpkgs }: let
    system = "x86_64-linux";
    pkgs = nixpkgs.legacyPackages.${system};
    vwPkgs = import nixpkgs { inherit system; overlays = [ vw.overlays.default ]; };
    vwBase = vwPkgs.vw-static-facet;
    vwPatched = vwBase.overrideAttrs (old: {
      patches = (old.patches or []) ++ [ ./packaging/common/vw-jes.patch ];
    });

  in {
    packages.${system}.default = (vw.lib.mkShell {
      inherit system;
      pname = "my-widget";
      src = ./.;
      facet = true;
      stdenv = pkgs.gccStdenv;

      # Объединены: pkg-config (для pkg_check_modules, если ещё где-то нужен)
      # и makeWrapper (для wrapProgram в postFixup)
      nativeBuildInputs = [
        pkgs.pkg-config
        pkgs.go
        pkgs.makeWrapper
        pkgs.shaderc
      ];

      buildInputs = [
        pkgs.tomlplusplus
        pkgs.cava
        pkgs.sdbus-cpp
      ];

      cmakeFlags = [ "-DJES_BUILD_LOCKSCREEN=ON" ];
      postFixup = ''
        if [ -x "$out/bin/jes-lock" ]; then
          wrapProgram "$out/bin/jes-lock" --prefix PATH : ${nixpkgs.lib.makeBinPath [ pkgs.ffmpeg ]}
        fi
        wrapProgram $out/bin/jes-cli --prefix PATH : ${nixpkgs.lib.makeBinPath [ pkgs.coreutils pkgs.findutils pkgs.gawk pkgs.gnugrep pkgs.gnused pkgs.jq pkgs.zip pkgs.unzip ]}
        wrapProgram $out/bin/jes-theme-index --prefix PATH : ${nixpkgs.lib.makeBinPath [ pkgs.ffmpeg ]}
        wrapProgram $out/bin/my-widget \
          --set VW_GLSLC "${pkgs.lib.getBin pkgs.shaderc}/bin/glslc" \
          --prefix PATH : ${nixpkgs.lib.makeBinPath [ pkgs.cava pkgs.shaderc pkgs.pamixer pkgs.pulseaudio pkgs.dbus pkgs.ffmpeg pkgs.python3 pkgs.glib pkgs.matugen pkgs.grim pkgs.wl-clipboard pkgs.pipewire pkgs.brightnessctl pkgs.ddcutil ]}
      '';
    }).overrideAttrs (old: {
      buildInputs = map (dep: if (dep.pname or null) == vwBase.pname then vwPatched else dep)
        old.buildInputs;
    });

    devShells.${system}.default = pkgs.mkShell {
      inputsFrom = [ self.packages.${system}.default ];
    };
  };
}
