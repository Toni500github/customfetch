{
  description = "customfetch, a modular information fetching tool focused on performance and customizability";

  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs?ref=nixos-unstable";
  };

  outputs =
    { self, nixpkgs, ... }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
      version = "2.0.0-beta1";

      mkCustomfetch =
        pkgs:
        {
          disablePlugins ? false,
        }:
        pkgs.stdenv.mkDerivation {
          pname = if disablePlugins then "customfetch-no-plugins" else "customfetch";
          inherit version;

          src = ./.;

          nativeBuildInputs = with pkgs; [
            cmake
            ninja
            pkg-config
            makeBinaryWrapper
          ];

          buildInputs = with pkgs; [
            glib
            wayland
            libsysprof-capture
          ];

          cmakeFlags = [
            "-DCMAKE_BUILD_TYPE=Release"
            "-DDISABLE_PLUGINS=${if disablePlugins then "ON" else "OFF"}"
          ];

          # For customfetch -V, since the build has no .git to read them from
          env = {
            HASH = self.rev or self.dirtyRev or "unknown";
            DIRTY = if self ? dirtyRev then "dirty" else "clean";
          };

          # The rpath of the libraries it dlopen()s, which fixup drops if added earlier. Not libxfce4util, whose
          # version would be nixpkgs' and not the running Xfce's. libgio finds no theme without the schemas and dconf
          postFixup = ''
            patchelf --add-rpath ${
              pkgs.lib.makeLibraryPath (
                with pkgs;
                [
                  glib
                  wayland
                ]
              )
            } "$out/bin/customfetch"
            wrapProgram "$out/bin/customfetch" \
              --prefix XDG_DATA_DIRS : "$out/share" \
              --suffix XDG_DATA_DIRS : ${pkgs.glib.getSchemaDataDirPath pkgs.gsettings-desktop-schemas} \
              --suffix GIO_EXTRA_MODULES : ${pkgs.dconf.lib}/lib/gio/modules
          ''
          + pkgs.lib.optionalString (!disablePlugins) ''
            wrapProgram "$out/bin/cufetchpm" --suffix PATH : ${pkgs.lib.makeBinPath [ pkgs.git ]}
          '';

          meta = with pkgs.lib; {
            description = "Modular information fetching tool focused on performance and customizability";
            homepage = "https://github.com/Toni500github/customfetch";
            license = licenses.bsd3;
            mainProgram = "customfetch";
            platforms = platforms.linux;
          };
        };
    in
    {
      packages = forAllSystems (pkgs: {
        customfetch = mkCustomfetch pkgs { };

        customfetch-no-plugins = mkCustomfetch pkgs {
          disablePlugins = true;
        };

        default = self.packages.${pkgs.stdenv.hostPlatform.system}.customfetch;
      });

      # nix develop: the build's dependencies and a debugger
      devShells = forAllSystems (pkgs: {
        default = pkgs.mkShell {
          inputsFrom = [ (mkCustomfetch pkgs { }) ];
          packages = with pkgs; [
            gdb
            git
          ];
        };
      });
    };
}
