{
  description = "YouMe Transformer firmware development tools";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";
  };

  outputs =
    { nixpkgs, ... }:
    let
      lib = nixpkgs.lib;

      devSystems = [
        "aarch64-darwin"
        "aarch64-linux"
        "x86_64-linux"
      ];
      forAllSystems = lib.genAttrs devSystems;
      pkgsFor = system: nixpkgs.legacyPackages.${system};
    in
    {
      formatter = forAllSystems (system: (pkgsFor system).nixfmt-tree);

      devShells = forAllSystems (
        system:
        let
          pkgs = pkgsFor system;

          # On macOS 27, LLVM 21's AddressSanitizer hangs at startup, so the host tests build with LLVM 22.
          mkShell =
            if pkgs.stdenv.hostPlatform.isDarwin then
              pkgs.mkShell.override { stdenv = pkgs.llvmPackages_22.stdenv; }
            else
              pkgs.mkShell;
        in
        lib.optionalAttrs (lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.gcc-arm-embedded) {
          default = mkShell {
            packages = [
              pkgs.cmake
              pkgs.gcc-arm-embedded
              pkgs.git
              pkgs.picotool
              pkgs.python3
              pkgs.tio
            ];
            PICO_TOOLCHAIN_PATH = "${pkgs.gcc-arm-embedded}";
            picotool_DIR = "${pkgs.picotool}/lib/cmake/picotool";
          };
        }
      );
    };
}
