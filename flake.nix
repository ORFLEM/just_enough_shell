{
  description = "Just Enough Shell for Wayland";

  inputs.vw.url = "github:binarylinuxx/vw/7bfb6e85035df62b61678b6dfc61eb1214efde89";
  inputs.vw.inputs.nixpkgs.follows = "nixpkgs";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.11";

  outputs = { self, vw, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs {
        inherit system;
        overlays = [ vw.overlays.default ];
      };
      vwCpu = pkgs.vw-static-facet.overrideAttrs (old: {
        pname = old.pname + "-software-fallback";
        cmakeFlags = (old.cmakeFlags or []) ++ [ "-DVW_ENABLE_SOFTWARE_FALLBACK=ON" ];
        patches = (old.patches or []) ++ [ ./packaging/common/vw-refresh-deadline.patch ];
      });
      src = nixpkgs.lib.cleanSourceWith {
        src = nixpkgs.lib.cleanSource ./.;
        filter = path: _: !(builtins.elem (baseNameOf path) [ "build" "result" ]);
      };
      jes = pkgs.callPackage ./packaging/nix/package.nix {
        vw-static-facet = vwCpu;
        inherit src;
        version = "2026.12.19";
      };
      packageFor = pkgs:
        let system = pkgs.stdenv.hostPlatform.system;
        in self.packages.${system}.jes-shell or
          (throw "JES does not currently export a package for ${system}; set programs.jes.package to a compatible build.");
      testModule = settings: (nixpkgs.lib.nixosSystem {
        inherit system;
        modules = [ self.nixosModules.default { system.stateVersion = "26.11"; } settings ];
      }).config;
    in
    {
      packages.${system} = {
        jes-shell = jes;
        default = jes;
      };

      overlays.default = _final: prev: {
        jes-shell = packageFor prev;
      };

      nixosModules.default = import ./packaging/nix/module.nix { defaultPackage = packageFor; };

      devShells.${system}.default = (pkgs.mkShell.override { stdenv = pkgs.clangStdenv; }) {
        inputsFrom = [ jes ];
      };

      checks.${system} = {
        package-cli = pkgs.runCommand "jes-shell-check-cli" {} ''
          ${pkgs.bashInteractive}/bin/bash --noprofile --norc -e <<'JES_CHECK'
          export HOME="$TMPDIR"
          "${jes}/bin/jes-cli" --version | grep -Ex 'v[0-9]{2}\.[0-9]{2}\.[0-9]{4}'
          "${jes}/bin/jes-cli" --help | grep -F start-daemon
          HOME="$TMPDIR/fresh" XDG_CONFIG_HOME="$TMPDIR/fresh-xdg" "${jes}/bin/jes-cli" initConf
          fresh="$TMPDIR/fresh/.config/JES"
          grep -Fx '[plugins]' "$fresh/config.toml"
          grep -F 'config = "plugins.toml"' "$fresh/config.toml"
          test -f "$fresh/plugins.toml"
          test -d "$TMPDIR/fresh-xdg/JES/plugins"
          test ! -e "$fresh/wallpaper.toml"
          test -r "$("${jes}/bin/jes-cli" configRef plugins)"
          test -x "${jes}/bin/jes-daemon"
          test -x "${jes}/bin/jes-plugin-host"
          test -x "${jes}/bin/jes-native-build"
          test -r "${jes}/include/jes/jes-native-panel.h"
          test -x "${jes}/bin/jes-lock"
          "${pkgs.bash}/bin/bash" -n "${jes}/share/bash-completion/completions/jes-cli"
          mkdir -p "$HOME/.cache/JES" "$HOME/.config/JES/plugins/Sample Plugin"
          printf '%s\n' 'Blocked Plugin' > "$HOME/.cache/JES/blacklist"
          printf '%s\n' '{"name":"Sample Plugin"}' > "$HOME/.config/JES/plugins/Sample Plugin/manifest.json"
          source "${jes}/share/bash-completion/completions/jes-cli"
          COMP_WORDS=("${jes}/bin/jes-cli" blacklistRemove Blo)
          COMP_CWORD=2
          _jes_cli_completion
          test "''${#COMPREPLY[@]}" -eq 1
          test "''${COMPREPLY[0]}" = "Blocked Plugin"
          COMP_WORDS=("${jes}/bin/jes-cli" makePlugin)
          _jes_cli_completion
          test "''${COMPREPLY[0]}" = "Sample Plugin"
          test "$("${jes}/bin/jes-cli" __complete makePlugin "Sample Plugin" 7)" = 7
          test "$("${jes}/bin/jes-cli" __complete blacklistAdd S)" = "Sample Plugin"
          test ! -e "${jes}/bin/my-widget"
          for tool in "${jes}/share/my-widget/scripts/"*theme*.py "${jes}/share/my-widget/scripts/"*btop*.py; do
            test ! -e "$tool"
          done
          unset JES_BIN JES_IPC_BIN
          set --
          source "${jes}/bin/.jes-cli-wrapped"
          test "$(find_shell_binary)" = "${jes}/bin/jes-daemon"
          touch "$out"
          JES_CHECK
        '';
        nixos-module =
          let
            enabled = testModule { programs.jes.enable = true; };
            disabled = testModule {};
            override = testModule { programs.jes = { enable = true; package = pkgs.hello; }; };
            installed = package: cfg: builtins.elem package cfg.environment.systemPackages;
          in
          assert installed jes enabled;
          assert !(installed jes disabled);
          assert installed pkgs.hello override && !(installed jes override);
          assert !(enabled.systemd.user.services ? jes);
          assert !(enabled.systemd.user.services ? jes-config-init);
          pkgs.runCommand "jes-nixos-module-check" {} ''touch "$out"'';
      };
    };
}
