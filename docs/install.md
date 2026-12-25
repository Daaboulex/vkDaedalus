# Install

## NixOS

1. Add vkDaedalus as a flake input:

   ```nix
   inputs.vkdaedalus = {
     url = "github:Daaboulex/vkDaedalus";
     inputs.nixpkgs.follows = "nixpkgs";
   };
   ```

2. Add its overlay:

   ```nix
   nixpkgs.overlays = [ inputs.vkdaedalus.overlays.default ];
   ```

3. Install the layer, and the 32-bit build for older Wine games that run without WoW64. Each manifest
   names its architecture, so the Vulkan loader picks the right one:

   ```nix
   hardware.graphics = {
     enable32Bit = true;
     extraPackages = [ pkgs.vkdaedalus ];
     extraPackages32 = [ inputs.vkdaedalus.packages.x86_64-linux.vkdaedalus-i686 ];
   };
   ```

4. Put its commands on `PATH`, which the graphics option does not, and with them the desktop
   application if you want it:

   ```nix
   environment.systemPackages = [
     pkgs.vkdaedalus
     pkgs.vkdaedalus-application
   ];
   ```

## Arch and CachyOS

```bash
git clone https://github.com/Daaboulex/vkDaedalus.git
cd vkDaedalus/packaging/arch
makepkg -si
```

It installs two packages, the layer with its commands and the desktop application. They replace the
earlier `vkbasalt-overlay-wayland-git` and install beside upstream `vkbasalt`, which loads only when
`ENABLE_VKBASALT` is set. If both run in one game, effects apply twice and vkDaedalus says so in its log.

## Debian and Ubuntu

```bash
sudo apt install devscripts equivs git meson
git clone https://github.com/Daaboulex/vkDaedalus.git
cd vkDaedalus
sudo mk-build-deps --install --remove packaging/debian/control
packaging/package.sh debian build/packages
sudo apt install ./build/packages/*.deb
```

## Fedora

```bash
sudo dnf install dnf5-plugins git meson rpm-build
git clone https://github.com/Daaboulex/vkDaedalus.git
cd vkDaedalus
sudo dnf builddep packaging/rpm/vkdaedalus.spec
packaging/package.sh fedora build/packages
sudo dnf install ./build/packages/*.rpm
```

## Other distributions

Build with meson and install the result:

```bash
meson setup build
ninja -C build
meson install -C build
```

`meson setup` fetches the third-party sources at the commits `flake.lock` pins and checks each against
its hash, so that step needs a network connection.

The desktop application is built with `-Dwith_app=true`. It needs Qt 6 with Qt Quick, Kirigami, the
`org.kde.desktop` Qt Quick style, KColorScheme, KConfig, KGuiAddons, KIconThemes and the Breeze colour
schemes and icons. `-Dwith_so=false -Dwith_json=false` builds it without the layer.

Next: [use vkDaedalus in a game](use.md).
