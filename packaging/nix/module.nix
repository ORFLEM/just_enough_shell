{ defaultPackage }:
{ config, lib, pkgs, ... }:
let
  cfg = config.programs.jes;
in
{
  options.programs.jes = {
    enable = lib.mkEnableOption "Just Enough Shell";
    package = lib.mkOption {
      type = lib.types.package;
      default = defaultPackage pkgs;
      description = "The JES package to install. Enabling JES does not start it automatically.";
    };
  };

  config = lib.mkIf cfg.enable {
    environment.systemPackages = [ cfg.package ];
  };
}
