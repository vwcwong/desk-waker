{
  description = "Desk Waker firmware development shell";

  inputs.esp-dev.url = "github:mirrexagon/nixpkgs-esp-dev";

  outputs =
    { esp-dev, ... }:
    let
      nixpkgs = esp-dev.inputs.nixpkgs;
    in
    {
      devShells = nixpkgs.lib.genAttrs (builtins.attrNames esp-dev.packages) (system: {
        default = nixpkgs.legacyPackages.${system}.mkShell {
          packages = [ esp-dev.packages.${system}.esp-idf-xtensa ];
        };
      });
    };
}
