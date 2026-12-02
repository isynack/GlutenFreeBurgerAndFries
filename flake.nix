{
  description = "C project with CMake and SDL3";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};

        # Libraries exposed to CMake via CMAKE_PREFIX_PATH
        libraries = with pkgs; [
          sdl3
          # Add companion SDL libraries if needed later:
          # sdl3-image
          # sdl3-ttf
        ];

        # Build tools
        buildTools = with pkgs; [
          # gcc
          cmake
          ninja # optional, speeds up CMake builds
          pkg-config
        ];
      in
      {
        devShells.default = pkgs.mkShell {
          nativeBuildInputs = buildTools;
          buildInputs = libraries;

          packages = with pkgs; [
            gdb
            #valgrind
            clang-tools
          ];
        };

        packages.default = pkgs.stdenv.mkDerivation {
          pname = "digital";
          version = "0.1.0";
          src = pkgs.lib.cleanSource ./.;

          nativeBuildInputs = buildTools;
          buildInputs = libraries;
          # stdenv automatically runs cmake configure, build, and install
        };
      }
    );
}
