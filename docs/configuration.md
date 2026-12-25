# Configuration

vkDaedalus keeps its files in `~/.config/vkdaedalus/`, made at the first start:

| File | Written by | Holds |
|---|---|---|
| `vkdaedalus.conf` | you | effects and their settings for every program; until you write one, the installed default `share/vkdaedalus/vkdaedalus.conf` is read; the overlay never rewrites it |
| `settings.conf` | the overlay and the application | the keys, the effect limit, auto-apply and the other options of the Settings page |
| `profiles/<name>.conf` | the overlay; the application makes, renames, deletes and imports one | a profile any game can run; `default` is the one a game runs until it picks another |
| `configs/<program>.conf` | the overlay | a program's own settings: Safe Anti-Cheat |
| `configs/.active_profiles` | the overlay and the application | which profile each program runs, one `program=profile` per line |
| `shader_manager.conf` | the overlay | the shader and texture folders |
| `application.conf` | the application | how it looks: `colours` is `desktop` or the name of an installed KDE colour scheme, `accent` is `breeze-purple`, `scheme` or a colour such as `#2ecc71`, `controls` is `desktop`, `plasma`, `gnome` or `plain` |

Beside its log in `$XDG_STATE_HOME/vkdaedalus/`, the layer keeps `runs/<program>.conf`: what it saw the
last time that program made a swapchain.

- `window` is `wayland`, `xwayland` or `x11`.
- `game` names the launcher and its game, such as `steam:<app id>` or `lutris:<name>`.
- `files` are the files its command named. `vkdaedalus-run` finds the program by them at the next start of
  the same files, to read that program's profile before the game runs.
- `leftOut = true` marks a program `vkdaedalus-run` keeps the layer out of.

Deleting it loses nothing but that note.

## settings.conf

Behind the name of a setting that differs from its default stands an arrow. Its tooltip names the
default, and a click on it sets the default back.

A running game follows this file: a key, a colour or the HUD changed in another game or in the
application counts at once. `maxEffects`, `enableOnLaunch`, `depthCapture`, `effectGpuTiming` and
`liveReshadeUniforms`, changed there, count from the game's next start.

- `palette` is the colour scheme. `breeze`, the default, is Breeze dark in purple. `desktop` takes the
  colours KDE Plasma uses; where there are none, or they are too light, it draws dark Breeze, with the
  desktop's accent where there is one.
- `accent` is a colour over any scheme, as six hexadecimal digits such as `2ecc71`; a `#` starts a
  comment. Without the line the scheme keeps its own. A colour that would not read on the panel is
  lightened or darkened until it does.

## Profiles

A profile holds effects with their values, and these lines:

```ini
gpus = 10de:21c4,1002:13c0
effectsAfterFrameGeneration = false
frameGenerationLayer = mako
```

`frameGenerationLayer` is `lsfg-vk` or `mako`, the frame generation layer `vkdaedalus-run` loads for the games that run
the profile. A profile without it runs lsfg-vk when both are installed and the one installed when only one is.

A program's own file holds what belongs to the game, whichever profile it runs:

```ini
safeAntiCheat = true
```

A program is named after its executable. Under Wine and Proton it is named after the `.exe` it runs,
such as `witcher3.exe`. A new Wine game runs the profile that the shared Wine name runs, with Safe
Anti-Cheat on.

In the overlay's profile menu:

- Renaming a profile takes every game that runs it along.
- Deleting a profile sends its games back to `default`.
- Picking `none` asks first, then stops the effects at once and hands the game its own swapchain when
  the game rebuilds it. Until the game closes, the overlay key brings vkDaedalus back. At the next
  start nothing of vkDaedalus loads in that game.

A named profile whose file is missing runs `default`, and the log says so. An effect whose saved file is
gone runs from a file of that file's name in `reshadeIncludePath` or a shader folder, or else from one
of the effect's own name there, and the log names both.

## Moved from older versions

- A folder from before the rename, `~/.config/vkBasalt-overlay`, moves over at the first start, its
  `vkBasalt.conf` as `vkdaedalus.conf`. Links, such as ones a home-manager module placed, and files the
  new folder already has stay where they are. The old shader cache, `~/.cache/vkBasalt-overlay`, is no
  longer read.
- Profiles from before they were shared, `configs/<program>.conf` and `configs/<program>@<name>.conf`,
  move to `profiles/` at the first start, after `configs/` is copied to `configs.before-shared-profiles`.
  A program's own file becomes the profile named after the program. A named one keeps its name, unless
  two programs had one by that name; then the program's name goes in front. Each program keeps running
  what it ran, with the Safe Anti-Cheat that profile had.
