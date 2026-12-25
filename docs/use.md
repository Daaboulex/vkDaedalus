# Use vkDaedalus in a game

## Steam

1. Set the game's launch options to:

   ```text
   vkdaedalus-run %command%
   ```

2. Start the game and press `End` to open the overlay.

Or have it set for you, [from a terminal](#switch-games-on-from-a-terminal) or [in the application](#the-application).

## The same for Lutris, Heroic and Faugus Launcher

Each has a setting per game for the command:

| Launcher | Setting | Value |
| --- | --- | --- |
| Lutris | System options, Command prefix (an advanced option) | `vkdaedalus-run` |
| Heroic | Advanced, Wrapper command | `/usr/bin/env` with the argument `vkdaedalus-run` |
| Faugus Launcher | Launch Arguments | `vkdaedalus-run` on the last line |

It goes behind every other wrapper the game has.

## Switch games on from a terminal

```bash
vkdaedalus-games on steam:<app id>
```

`vkdaedalus-games` alone lists the installed games of Steam, Lutris, Heroic and Faugus Launcher, each with
its key and whether it starts with vkDaedalus. `off` takes it out again. A game keeps its other launch
options and wrappers either way.

- Steam, Heroic and Faugus Launcher write the launch options they hold over a change made to their files,
  so nothing is changed while they run. Lutris reads a game's file at each start and can stay open.
- The file as it was before the change stays beside it, its name ending in `.before-vkdaedalus`.
- A launcher installed as a Flatpak or a Snap is named and its games are not listed: inside that sandbox
  there is no `vkdaedalus-run`.
- A game that Lutris or Faugus Launcher starts through Steam is switched on in Steam.

## The application

`vkdaedalus`, the desktop application, does the same with a switch per game, and holds what needs no
running game:

- **Games** lists the installed games of the four launchers, with a search and a button that switches
  every game on or off, which can be undone. Under a game that ran with vkDaedalus stand
  the programs it ran as, each with its window system (Wayland, XWayland or X11) and the profile it runs, which you pick
  there. A program no launcher started, such as one you start with `vkdaedalus-run` yourself, is listed
  below them.
- **Profiles** makes, duplicates, renames and deletes profiles, and exports and imports them. An
  exported profile leaves out what belongs to one machine: its GPUs and the folders its files lie in.
  Importing looks each effect's file up in your shader folders and names the ones that are not there.
- **Settings** has two parts. "Overlay in games" picks the key that opens the overlay, its colours and
  accent, the HUD and the launch notice; a running game follows within a second. "This window" picks the
  application's own colours, accent and the shape of its buttons and lists. The colours and the shape
  follow the desktop and the accent is Breeze purple until you pick something else.

The effects themselves, their values and their order are set in the overlay, over the running game.

![The Games page](screenshots/app-games.png)

The picture shows a library made up for it.

`vkdaedalus-run` loads the layer, preloads the input hook that keeps the game's input while the overlay
is open, and keeps vkDaedalus to the game:

- A Windows game: the program it starts, the other programs in that game's folder, and the program that
  drew the game the last time. A store or a launcher the game opens from another folder is left out. The
  application lists it, and a profile picked there brings vkDaedalus into it.
- A native game: every program it starts, so a script, an AppImage or a wrapper works as well.

Every other process under it loads nothing.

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

## Other launchers

Put `vkdaedalus-run` in the launcher's setting for a wrapper or a command prefix. Where a launcher has
only environment variables, set `ENABLE_VKDAEDALUS=1`. Every Vulkan program the game starts then loads the
layer. Without the input hook that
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
