# Use vkDaedalus in a game

## Steam

1. Set the game's launch options to:

   ```text
   vkdaedalus-run %command%
   ```

2. Start the game and press `End` to open the overlay.

Or have it set for you, with Steam closed:

```bash
vkdaedalus-games on steam:<app id>
```

`vkdaedalus-games` alone lists the installed Steam games, each with its key and whether it starts with
vkDaedalus. `off` takes it out again. A game keeps its other launch options either way. A running Steam
reads no change made to its file and writes its own launch options over it, so nothing is changed while
Steam runs. The file as it was before the change stays beside it as `localconfig.vdf.before-vkdaedalus`.

## The application

`vkdaedalus`, the desktop application, does the same with a switch per game, and holds what needs no
running game:

- **Games** lists the installed Steam games. Under a game that ran with vkDaedalus stand the programs it
  ran as, each with its window system (Wayland, XWayland or X11) and the profile it runs, which you pick
  there. A program no launcher started, such as one you start with `vkdaedalus-run` yourself, is listed
  below them.
- **Profiles** makes, duplicates, renames and deletes profiles, and exports and imports them. An
  exported profile leaves out what belongs to one machine: its GPUs and the folders its files lie in.
  Importing looks each effect's file up in your shader folders and names the ones that are not there.
- **Settings** picks the accent colour: Breeze purple, the desktop's, or your own.

The effects themselves, their values and their order are set in the overlay, over the running game.

![The Games page](screenshots/app-games.png)

The picture shows a library made up for it.

`vkdaedalus-run` loads the layer, preloads the input hook that keeps the game's input while the overlay
is open, and keeps vkDaedalus to the game: the program it starts and the other programs in that game's
folder. Every other process under it loads nothing.

## Pick a profile

Start the game on a profile:

```text
vkdaedalus-run --profile <name> %command%
```

Print or set a game's profile outside a launch:

```bash
vkdaedalus-profile <game> [<profile>]
```

Either one brings vkDaedalus back to a game set to `none`.

## Lutris and other launchers

Set `ENABLE_VKDAEDALUS=1` for the game. In Lutris it goes under System options, Environment variables.
Every Vulkan program the command starts then loads the layer. Without the input hook that
`vkdaedalus-run` preloads, the overlay cannot hold a Wayland game's input, and on X11 it falls back to a
keyboard and pointer grab, which a game holding the pointer refuses. It also loads no order layer and no
present counter, so with the effects before frame generation the frames shown are estimated.

To try the layer outside a game:

```bash
ENABLE_VKDAEDALUS=1 vkcube
```

## gamescope

gamescope removes `ENABLE_VKDAEDALUS` from the program it starts, so start `vkdaedalus-run` inside it:

```text
gamescope -W 2560 -H 1440 -- vkdaedalus-run %command%
```

Started outside gamescope, the layer applies to gamescope's own output instead.

See [keys](keys.md) for the overlay's keys and [configuration](configuration.md) for the files it keeps.
