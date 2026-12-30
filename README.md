# vkDaedalus

<!-- BEGIN generated:badges -->
[![CI](https://github.com/Daaboulex/vkDaedalus/actions/workflows/ci.yml/badge.svg)](https://github.com/Daaboulex/vkDaedalus/actions/workflows/ci.yml)
[![NixOS unstable](https://img.shields.io/badge/NixOS-unstable-78C0E8?logo=nixos&logoColor=white)](https://nixos.org)
[![License: Zlib](https://img.shields.io/badge/License-Zlib-blue.svg)](./LICENSE)
<!-- END generated:badges -->

![The vkDaedalus icon, a wing](app/icons/vkdaedalus.svg)

A Vulkan post-processing layer forked from vkBasalt, with an in-game overlay: add, tune and reorder
ReShade and built-in effects while the game runs, on X11 and Wayland, natively or under Wine and
Proton. It also switches lsfg-vk or MAKO frame generation per game, runs effects on a second GPU,
measures the frames the game draws and the frames shown, marking any figure it can only estimate,
and shows what it adds to each frame, with a log and a report for when something goes wrong.

Open the vkDaedalus application and switch a game on, or set its launch options in Steam to
`vkdaedalus-run %command%` yourself. Then start the game and press `End`.

![The overlay over a running game, page by page](docs/screenshots/tour.gif)

| Effects | Add effects | Frame generation with lsfg-vk | Frame generation with MAKO |
|---|---|---|---|
| ![The Effects page](docs/screenshots/ui-01-effects.png) | ![Adding effects](docs/screenshots/fx-09-two-chosen.png) | ![The Frame generation page running lsfg-vk](docs/screenshots/fg-03-on.png) | ![The Frame generation page running MAKO](docs/screenshots/all-02-frame-generation.png) |
| **Scaling** | **GPUs** | **Performance** | **Settings** |
| ![The Scaling page](docs/screenshots/all-03-scaling.png) | ![The GPUs page](docs/screenshots/ui-11-gpus.png) | ![The Performance page](docs/screenshots/ui-10-performance.png) | ![The Settings page](docs/screenshots/ui-09-settings.png) |

The screenshots are real frames from the live test's gallery.

## Features

- **Overlay** (`End`): a panel at the left edge, so the picture you tune stays in
  view beside it. It holds the profile and a page each for Effects, Frame
  generation, Scaling in a profile that runs MAKO, GPUs, Performance, Shaders,
  Debug, Keys and Settings. Hold `F8`
  or the eye to see the whole picture while the overlay stays open and
  the game still gets no input. It follows the desktop's scale (the Wayland
  output the game is on, or X11's Xft.dpi, or a size chosen in Settings), shrinks
  on a small display so the game keeps more than a third of the width, closes
  with its key or its close button, and draws its own pointer. Its colours are
  Breeze purple, KDE Plasma's own or another scheme, with any accent. No action is tied
  to Esc, so Esc can be bound like any key. Changes apply live; a setting read
  only when a game starts says so in its tooltip and shows Next launch while a
  saved change waits.
- **Effects**: CAS, RCAS, DLS, FXAA, SMAA, Deband and LUT built in, and ReShade
  FX shaders compiled by the upstream ReShade compiler. Add, remove, reorder by
  dragging, run several instances (`cas`, `cas.1`), tune every parameter type,
  edit an effect's preprocessor definitions and ReShade's global ones.
- **Profiles shared between games**: each game, detected from its executable (the
  `.exe` under Wine and Proton), runs one, and `none` keeps the layer out of a program.
- **Application** (`vkdaedalus`): a switch per game of Steam, Lutris, Heroic and Faugus Launcher instead
  of a launch option, the window system each game ran on (Wayland, XWayland or X11), the profile each of
  its programs runs, and profiles made, exported and imported. The overlay's key, colours and HUD are set
  there too. It looks like the desktop it runs on, in any KDE colour scheme and with Breeze purple, the
  scheme's accent or your own.
- **Shader manager**: point it at shader packs; it finds their `Shaders/` and
  `Textures/` folders and test-compiles every shader.
- **Frame generation** through lsfg-vk, MAKO with Lossless Scaling's model or
  MAKO's own MAKO FG: one choice per game in the overlay, tuned there too, with
  effects before or after it per game, and MAKO's scaling and pauses as MAKO
  reports them. A row MAKO ignores in this run is greyed with the reason. Frames
  are generated on the game's GPU, which lsfg-vk and MAKO FG require; MAKO LSFG
  can be given another GPU, and the page shows whether MAKO generates frames there.
- **Multi-GPU offload**: effects can run on another GPU. The GPUs page lists what
  runs on each GPU, sends an effect to another from there, shows frame generation
  under the GPU it runs on and MAKO's scaling on the game's GPU, and shows every
  GPU's usage and memory.
- **Performance page**: frame statistics and what vkDaedalus adds to a frame,
  every formula in [LATENCY.md](LATENCY.md): FPS over the last second, the rest
  over the last 10 seconds, the display's refresh and whether it is fixed or
  variable, where the compositor reports them. Under frame generation it gives the game's rate and the frames shown,
  counted below lsfg-vk or MAKO in a game started with `vkdaedalus-run`, and
  marks a figure it can only estimate with a ~. The Debug page's Frame path tab
  lists which figures this run measures and which it estimates.
- **HUD**: FPS and, by choice, frame time, slowest 1%, effects time and GPU usage
  at the top left while the overlay is closed, in Steam's levels or any mix of
  them (Settings, Interface), and under frame generation the frames shown, with a
  ~ where estimated; off, it draws nothing.
- **Settings say what you changed**: an arrow behind a name, in Settings and on
  every effect parameter, marks a value changed from its default, which its
  tooltip names, and a click sets it back.
- **Colour schemes**, Breeze purple by default, each holding text, warnings,
  errors and success at 4.5:1 on every surface (Settings, Interface, Colours).
- **Logs and a report**: the log also goes to
  `$XDG_STATE_HOME/vkdaedalus/vkdaedalus.log`, rotated once it grows past a size
  limit, lsfg-vk's beside it, and Export on the Debug page's Log tab writes one
  report, both logs, the GPUs, the layer order and the profile, to your download
  folder. The Log tab
  keeps warnings and errors from the start and the rest from when the page
  opened.
- **Safe Anti-Cheat**, on for every game by default: no effect reads depth.
- **The game gets no input while the overlay is open**: the input hook
  `vkdaedalus-run` preloads holds the game's keys, buttons and motion on Wayland
  and X11, and on X11 the pointer position a game reads or moves, with no grab,
  so a game holding the pointer is held too; a release
  whose press reached the game still does, so a held key does not stick. A
  game's own pointer grab, as Wine holds one for a cursor clipped to the window,
  is let go while the overlay is open and given back when it closes, beside
  Steam's overlay too, and under Proton the raw input of the whole prefix is
  held. Started without `vkdaedalus-run`, an X11 game gets a keyboard and pointer
  grab instead.

<!-- BEGIN generated:upstream -->
## Upstream

| | |
|---|---|
| **Project** | Fork of [DadSchoorse/vkBasalt](https://github.com/DadSchoorse/vkBasalt) via [Boux/vkBasalt_overlay](https://github.com/Boux/vkBasalt_overlay) |
| **License** | zlib |
| **Tracked** | Not tracked. Both upstreams are dormant; this fork is the continuation |

<!-- END generated:upstream -->

Until October 2026 this was vkBasalt Overlay. It read `ENABLE_VKBASALT` and the `VKBASALT_` variables
that upstream vkBasalt reads too, and Proton-CachyOS bundles upstream vkBasalt, so both could run in one
game; the new name ends that. It is written largely with AI assistance and tested on real GPUs by
`nix run .#live` ([TESTING.md](TESTING.md)). A heavy shader on a game already at full GPU load can still
stall it.

<!-- BEGIN generated:installation -->
## Installation

Add vkDaedalus as a flake input and its overlay:

```nix
{
  inputs.vkdaedalus = {
    url = "github:Daaboulex/vkDaedalus";
    inputs.nixpkgs.follows = "nixpkgs";
  };
}
```

```nix
nixpkgs.overlays = [ inputs.vkdaedalus.overlays.default ];
```

<!-- END generated:installation -->

[Install](docs/install.md) covers the 32-bit build, Arch and CachyOS, Debian and Ubuntu, Fedora and a build with meson.

## Documentation

| Page | What it covers |
|---|---|
| [Install](docs/install.md) | NixOS, Arch and CachyOS, Debian and Ubuntu, Fedora, meson |
| [Use vkDaedalus in a game](docs/use.md) | the application, launch options by hand, profiles, other launchers |
| [Keys](docs/keys.md) | the default keys and how to change them |
| [Configuration](docs/configuration.md) | every file vkDaedalus keeps and who writes it |
| [Environment variables](docs/environment.md) | every variable it reads |
| [ReShade shaders](docs/shaders.md) | shader packs, what runs, the compiled effects cache |
| [Frame generation](docs/frame-generation.md) | lsfg-vk or MAKO from the overlay, effects before or after it, MAKO's scaling |
| [Run effects on a second GPU](docs/second-gpu.md) | moving rows to another GPU and its limits |
| [Safe Anti-Cheat](docs/safe-anti-cheat.md) | what it turns off and what it cannot do |
| [Limitations](docs/limitations.md) | known limits and what applies only at the next start |
| [How it works](docs/how-it-works.md) | the frame, input, layer order, a second GPU, failures |
| [Performance](docs/performance.md) | how the cost of a frame with vkDaedalus is measured on your GPUs, and FPS counters under frame generation |
| [Development](docs/development.md) | building and testing |
| [Design](docs/design.md) | the decisions behind the code and the outside facts they rest on |
| [TESTING.md](TESTING.md), [LATENCY.md](LATENCY.md), [SHADER-COMPATIBILITY.md](SHADER-COMPATIBILITY.md) | what is tested, every timing formula, every shader pack's result |

## Credits

- **vkBasalt** by [@DadSchoorse](https://github.com/DadSchoorse) (Georg Lehmann), [zlib license](LICENSE)
- **vkBasalt Overlay** by [@Boux](https://github.com/Boux/vkBasalt_overlay): the ImGui overlay, effect management and shader manager
- **vkDaedalus** by [@Daaboulex](https://github.com/Daaboulex/vkDaedalus)
- **ReShade**'s shader compiler by [@crosire](https://github.com/crosire)
- **Dear ImGui** by [@ocornut](https://github.com/ocornut)
- **lsfg-vk** by [@PancakeTAS](https://github.com/PancakeTAS)
- **MAKO** by [@eugeniosegala](https://github.com/eugeniosegala/MAKO) (Eugenio Segala and contributors), [GPL-3.0-or-later](https://github.com/eugeniosegala/MAKO/blob/main/LICENSE.md)

<!-- BEGIN generated:footer -->
<!-- END generated:footer -->

## License

zlib, see [LICENSE](LICENSE).
