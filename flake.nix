{
  description = "Another Your MeowMeow Mate — Wayland-native desktop pet that chases your cursor under Hyprland";

  inputs = {
    nixpkgs.url      = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url  = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = import nixpkgs {
          inherit system;
          config.allowUnfreePredicate = pkg: nixpkgs.lib.getName pkg == "aymm";
        };
        package = pkgs.callPackage ./nix/default.nix {};
      in {
        packages.default = package;
        packages.aymm = package;
        packages.aymm-queen = package;
        apps.default = {
          type = "app";
          program = "${self.packages.${system}.default}/bin/aymm";
        };

        devShells.default = pkgs.mkShell {
          packages = with pkgs; [
            cmake pkg-config wayland wayland-protocols wayland-scanner cairo pango
            gcc gdb valgrind
          ];
        };
      });
}
