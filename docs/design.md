# Design

The decisions behind the code and the facts about outside systems they rest on. What the code, a
check's message or a test already says is not repeated here.

## Layer manifest

- The layer's API version has one source, `meson.build`. The manifest and the `specVersion` the layer
  reports are generated from it and never written by hand.
- The API version is cosmetic on Vulkan loaders from 1.3.228 on: they enable an implicit layer
  whatever version it names.
- The manifest uses the first file format version that has `library_arch`, which lets the loader tell
  the 64-bit build from the 32-bit one.

## ReShade level

- `__RESHADE__` names the ReShade runtime whose behaviour the layer keeps, not the version of the
  compiler it builds.
- The compiler is the one of the ReShade release the flake pins.
- The level rises only after every FX-relevant release note up to it is checked against the layer,
  item by item.

## ReShade passes

- ReShade draws a screen pass onto the picture itself. The layer draws it onto another image while the
  pass reads the picture, so what the pass leaves alone is filled in from the picture: the pass marks
  every pixel it draws in the depth buffer, and one more triangle fills the rest. A pass that blends,
  masks, writes its own depth or writes no colour gets the picture first.
- Whether a pass covers the screen is not read from its shaders: some effects move their triangle off
  the screen by a setting.
- A copy of the picture before every pass would show the same and move a whole frame of memory each
  time.

## Shader cache

- The cache key starts with a hash of the binary the cache code runs from. Any rebuild compiles once
  and reads no other build's entries, and nothing is bumped by hand.
- A hand-kept schema version is not used: one forgotten bump made every warm launch drop a field the
  renderer reads.

## Package source

- The Nix package builds from the files its build reads, and its version names no revision. A change
  to a doc, a workflow or a check then rebuilds neither the package nor a check built from it.
- Link-time optimisation was declined. It took 1.4 percent off the user instructions the layer adds to a
  frame with two effects, and it needs the compiler's own archive tool, which a plain meson build does
  not pick. A fifth of those instructions are the layer's own code, and two thirds are the driver
  recording the effects.

## Third-party sources

- lsfg-vk's source is under a Creative Commons licence that allows no derivatives and no commercial
  use. One check compiles it unmodified into a test probe. It is never linked into the layer and
  never shipped.
- MAKO's source, under the GPL, is pinned at a release only so that one check compiles MAKO's own
  file reader and status writer unmodified into a test probe. It is never linked into the layer and
  never shipped.
- The ReShade compiler is pinned at a release and carries the patches in
  `subprojects/packagefiles/reshade/`, applied by the Nix build and the meson build alike. The file
  list is the record.
- A lock refresh never moves the compiler: upstream rewrites it between releases, and the patches
  and the layer's calls into it are ported to one release at a time.
- A ReShade patch that upstream absorbs does not always stop applying. A resync reads every patch
  against upstream's code and drops what upstream now does itself.
- ImGui carries no patch, and none of its backends is built: the overlay draws through the layer's
  own renderer.
- The anti-cheat file rules are embedded at build time: a data file beside the layer is invisible
  inside Steam's container.
- The SMAA and FXAA shaders with their lookup textures and `stb_image_dds.h` are vendored in `src/`:
  their upstreams do not move.
- The Barlow fonts are vendored: an archive of their upstream repository is too large to fetch on
  every lock refresh.

## Programs and config files

- A program is named by the file name of its executable.
- A Wine or Proton game is named by the `.exe` in its arguments, searched from the first argument
  on: Wine rewrites the arguments to the game's Windows path.
- The kernel's process name is not used: the kernel cuts it to 15 characters.
- What a command names is often not what draws: a script, an AppImage and a wrapper start another
  program, and many Windows games start through a small program of their own. So a native command brings
  the layer into every program it starts, without Wine's own. A Windows command brings it into the program
  it names, the ones of that program's game folder and the one that drew the last time, because a game
  opens stores and helpers the layer has no place in.
- A Windows program that is kept out though it draws is recorded, so the application can list it. A
  profile set for a program brings the layer into it, whatever started it.
- A profile is needed before the game starts, for the order of the layers. `vkdaedalus-run` takes the
  profile of the program that drew the last time the same files were started, and the profile of the
  program the command names until then. A start is told by the files its command names: two games behind
  one wrapper differ in them. The other arguments are not kept, as a launcher passes a login token there.
- A program that starts for the first time takes the profile of the program that started it, when that one
  has a profile set.
- One function, `programBypassed`, decides whether the layer stays out of a program. The dispatch,
  the config load and the instance and device creation all read it, so a bypassed program gets no
  hook and its create info passes on untouched.
- `shader_manager.conf` keeps each value whole, with no quoting and no comment stripping: a path can
  hold `#`. A value written there is never quoted.

## Launchers

- vkDaedalus is switched on for a game in the launcher's own setting for that game: Steam's launch
  options, Lutris's command prefix, Heroic's wrappers, Faugus Launcher's launch arguments. A Steam
  compatibility tool wrapping the game's own was rejected: it takes the place
  of the tool the user chose, and a native game takes none. A preload for the whole session was
  rejected: the layer stays out of every program that is not the game.
- `vkdaedalus-run` goes directly before the game, behind every other wrapper, so it runs inside
  gamescope and the wrappers before it load nothing.
- Steam's `localconfig.vdf` and a game's Lutris file are edited as text: one value is replaced or one line
  is added, and every other byte stays. Lutris's file is read with libyaml, by the author of the reader
  Lutris uses, and an edit counts only when the file read again differs in that one value: a layout it
  cannot edit so is refused. The files of Heroic and Faugus Launcher are written in the form each writes
  itself. Switching off removes what switching on added.
- Steam, Heroic and Faugus Launcher write what they hold in memory over a change made to their files, so
  a change is refused while they run. Lutris reads a game's file again at each start, so it may run.
- A game of Lutris or Heroic without a wrapper of its own has the one its runner or every game has.
  Switched on it keeps that one in front, and switched off it follows it again.
- Heroic gets `/usr/bin/env vkdaedalus-run`: it runs the first wrapper of a native game added by hand as a
  file in the current folder, so a bare name is not found, and a full path would tie the game to where
  `vkdaedalus-run` is installed today.
- Nothing is written when one game of a call is refused. When a file cannot be written after others were,
  the games that did change are told with the problem.
- A game is switched on only where `vkdaedalus-run` is in a folder of `PATH`: with the name in its
  launch options and no such program, the game would not start.
- A Steam tool, a Proton or a runtime, is told from a game by the `toolmanifest.vdf` in its folder. The
  Steamworks redistributables carry none and are left out by their app id.
- The account is the one `loginusers.vdf` marks as the most recent.
- A launcher in a Flatpak or Snap sandbox is named and not written to: its games start inside the sandbox,
  where `vkdaedalus-run` is not.
- The reading and writing of launchers has no Vulkan and no window in it, so a command and a desktop
  application share it.
- Which program a launcher's game runs as is recorded by the layer, not guessed from the game's files:
  at its first swapchain the layer writes the program's name, its window system, the game its launcher
  named in the environment and the files its command named to the state folder. A game is told from its
  program only after it ran once with the layer.
- Steam names a game by `SteamAppId`, Heroic by `HEROIC_APP_NAME`, Faugus Launcher by `FAUGUSID` and
  Lutris, where `LUTRIS_GAME_UUID` is set, by the name in `GAME_NAME`. Where `UMU_ID` is set the
  `SteamAppId` is umu's and not Steam's. Two Lutris games of one name share their programs.
- The window is Wayland when the game made a Wayland surface. An X11 surface is XWayland when the X
  server has the `XWAYLAND` extension or an input device whose name starts `xwayland-`, which an
  Xwayland from before that extension has too, and X11 otherwise.

## The application

- The application holds what needs no running game: which games start with vkDaedalus, which profile a
  program runs, and making, sharing and removing profiles. Effects, their values and their order stay in
  the overlay, where a change shows in the frame at once.
- It is Qt Quick with Kirigami, in C++, so it shares the code that reads launchers and profiles with the
  layer's tools, and one program fits a desktop and a handheld. It loads no Vulkan and none of the layer.
- It looks like the desktop it runs on. On Plasma the `org.kde.desktop` style draws with the desktop's
  own widgets. Elsewhere the application draws its controls itself, in the shape a sheet in `app/sheets/`
  gives for that desktop, or in a plain one where no sheet names it. A new desktop is one more sheet.
  The controls and the sheets are those of Flingshot, so both look the same on one desktop.
- Its colours are always a KDE colour scheme, so every part takes them from one place: Plasma's own on
  Plasma, else Breeze's light or dark one by what the settings portal says, else the installed one that
  was picked. The portal's accent and high contrast are followed as well, while it runs. GNOME's portal
  counts before a KDE scheme left in the home. A portal that does not answer in half a second is followed
  once it does, so it never holds the window back.
- The accent is applied as Plasma applies one: the selection, the focus and hover decoration and the
  links take it, with each text colour chosen by contrast.
- Qt takes the style of its controls once, before the window, so another shape shows when the
  application opens again.
- Its icons go through KIconThemes, so they take the colours of the scheme on any desktop.
- Only Steam gets a button that closes it: it is the one launcher with a command for that.
- A shared profile is its text without the lines of one machine. The file of an effect is carried as its
  name alone and looked up in the receiver's shader folders at import. An effect naming a built-in type
  has no file and keeps its line.

## Device creation and handles

- When creating the device with a queue of the layer's own fails and the driver made no device, the
  layer creates it again with the game's queues, on the chain link as it stood before the first
  attempt: every layer below moves the link on in place.
- When a layer below fails a device the driver did make, the layer returns the error and does not
  ask again. The loader counts that device until the game destroys it, so a second ask would count
  one device twice.
- Every command buffer the layer allocates, and its own queue, carries the device's loader dispatch.
  A handle without it is invisible to drivers and aborts the game once a layer below looks it up.

## Swapchain

- The layer adds usage bits to the game's swapchain request and never replaces them: a frame
  generation layer below needs the transfer bits to stay.
- The pool of images the game receives grows only at its end: the game holds the first handles for
  the swapchain's life.
- A swapchain made after the first at a new size or format runs a plain copy until no other
  swapchain has been made for 200 ms, then that swapchain alone gets its effects back. One that
  replaces a swapchain of the same size and format, as a frame generation layer's live change does,
  gets its effects at once. A swapchain named as the old one of a new
  swapchain is retired and never rebuilt: the driver may free its images while it still exists, and
  a frame generation layer above keeps it until its last present is retired.

## Waits

- Work submitted without a fence, because its fence could not be made, is waited out by draining the
  queue it went to. When that is a queue of the game, the drain can still race another game thread.

## Overlay renderer

- Each swapchain owns its overlay draws, and the layer's own renderer draws them. MangoHud and the
  Mesa overlay have the same shape.
- A swapchain's draws are sized from its own image count. With a frame generation layer raising the
  image count of each new swapchain, draws sized for an earlier swapchain left the overlay missing on
  the new image index.
- ImGui keeps one current context per process, so each device's overlay has a context of its own and
  makes it current before every frame.
- No live lane runs two devices with the overlay open. The source check is all that holds the
  context rule.

## Overlay layout

- The overlay is a panel docked at the left edge. A page in the middle of the frame covers the picture
  an effect is tuned on.
- It never dims or tints the game around it: that falsifies the colours being judged.
- Every page is one click away on the rail. Each has its heading and its main switch in one line, one
  list that scrolls, and a footer that stays in place.
- A switch sits at the right end of its row and a slider has a line of its own, so every control ends
  at one edge and a slider is as long as the panel allows.
- Its lowest opacity is the lowest at which text, warnings and errors still read at 4.5:1 over a white
  picture. The accent is no text colour: it only has to stand out at 3:1.
- An accent is lightened or darkened until it reads, so any colour can be picked.
- The scheme that follows the desktop keeps a dark panel when the desktop is light, or so grey that text
  cannot read on it, and takes only the accent: a light panel beside a dark game glares.
- A label is one or two words, in the wrapped tool's own terms, and right for its count: 1 GPU, 2 GPUs.
- Nobody types a path. The overlay finds what it can itself and offers one action, and it logs by
  default, with an Export button.
- A problem is shown and fixed on the control that causes it.
- Every setting of a feature is on that feature's own card, and a page controls only its own subject.
- The GPUs page is the one overview of what runs on each GPU, and effects are moved there. Frame
  generation and scaling show locked on it: each is moved on its own page.
- A game needs at most one or two variables. Everything else is a control of the overlay, saved in a
  profile.

## Overlay status

- Every status the overlay states is one badge of the kit: a fill of its tone over the surface, an
  icon in the tone and short text. Green runs now, grey is off, amber waits for something, red is a
  fault and the palette's info colour informs. The text is a lighter shade of the tone: the tone's
  own colour on its own fill read below 4.5:1 on several palettes.
- A setting read only when a game starts says so in its tooltip, and its row shows an amber Next
  launch badge only while the saved value differs from the one the run started with. A row keeps no
  empty room for it.
- Whether the display refreshes at a fixed or a variable rate comes from Wayland's presentation-time
  protocol, for the frame shown last. It is bound at version 1 on purpose: only that version makes the
  compositor send a refresh of 0 for a display with no constant rate. An X11 window has no such report,
  and a fixed rate does not say whether the display could vary it.
- The kernel's `VRR_ENABLED` property was declined for this: the first program to open the display's
  device while no compositor holds it becomes its master, which a game must never be.

## Colour spaces

- The overlay's colours are sRGB, and its fragment shader turns them into what the swapchain stores:
  linear values for a format that encodes sRGB on write, linear values scaled to the SDR white for
  scRGB, and BT.2020 values in PQ at the SDR white for HDR10. Written as they are, its white was
  10000 nits on HDR10, 80 nits and read as linear on scRGB, and encoded twice in an sRGB format.
- Vulkan does not report the display's level for SDR white, so that level is a setting. Its default
  is 203 nits, the reference white of ITU-R BT.2408.
- A colour space with no conversion gets the overlay's colours as they are, and the log names it.
- A built-in effect works on the values the swapchain stores. On a 10-bit swapchain those stay
  within 0 to 1, in sRGB and in PQ alike, and every built-in keeps a flat field as it is.
- cas, rcas and lut cut every value to 0 to 1, so they are left out in scRGB, whose float format holds
  values above 1 and below 0. A float format in plain sRGB keeps to 0 to 1, and there they run.
  Scaling to that range and back was declined: it needs a peak that no call reports, and it loses the
  negative values of a wide gamut.
- weston's Vulkan renderer has no colour manager, and only the colour manager offers a client an
  HDR colour space. So the colour lane runs a session of its own on weston's GL renderer.
- Headless weston has no keyboard. The colour probe also makes a Vulkan surface for an X11 window,
  as a game under gamescope's WSI layer has, so the overlay key reaches it over X11.

## Safe Anti-Cheat

- It is on by default, so that no game causes a ban by accident.
- It has one value. That value is read at start, on a config switch and on a file change, and never
  on a plain rebuild: the switch's own rebuild has to keep the click.
- It masks depth capture and does not overwrite it, so the stored setting survives.
- An effect it refuses is left out and marked. The refusal is never saved and never disables the
  effect.
- It does not hide the layer and never says it does.
- The search of the game's folder for anti-cheat files runs on a thread of its own, and only a reader
  that needs the answer waits for it. Matched in place, a folder at the entry limit held the start
  back by about a second, nearly all of it in `std::regex`.

## Input

- X11 support is always compiled in. X11 is not going away, and the layer supports old games.
- The mouse is read once per frame, in the present path. A read drains the wheel, so two readers in
  one frame split its scrolling. On X11 it also halves the round trips to the server.
- The overlay binds its own pointer when it opens. Hyprland tells a new pointer nothing until the mouse
  moves, so there the overlay's pointer starts in the top left corner. sway and GNOME say where it is
  at once.

## Input hook

- The hook is a preloaded library: a game's listeners have to be wrapped from the start of the
  process.
- Each function the hook takes over calls the next definition after the hook in the dynamic
  loader's order, so another library that hooks the same function before it, as Steam's overlay
  does with `XGrabPointer`, is passed on rather than called again. Only when no later definition
  exists, as when Wine loads libwayland-client or libX11 in a local scope, does it call the one
  inside that library's own file. Steam's overlay takes over `dlsym` and answers a lookup of a
  function it hooks (`XGrabPointer`, `XUngrabPointer`, `XCloseDisplay`) with its own, through
  libX11's handle too; only `RTLD_NEXT` gets the next definition. A lookup through the library's
  handle found the overlay, which called the hook back and locked it. The overlay needs libGL, which
  loads libX11 in the global scope, so `RTLD_NEXT` finds libX11 wherever the overlay runs.
- The layer finds the hook through one exported table. The hook never calls into the layer, which
  may unload.
- Wine's `SetCursorPos` warps the pointer while Wine holds a pointer grab, which no event filter
  sees. So the hook answers the pointer query and takes the warp itself.
- The pointer is held where it was when the overlay opened, read by the layer on its own display:
  Wine reads the pointer late.
- A game with a locked camera clips the cursor to one pixel, which Wine holds as a pointer grab
  confined to that pixel, and the overlay reads that same pointer. So while the overlay is open the
  hook lets go of the game's pointer grab and keeps any grab the game asks for meanwhile, then gives
  it back before the game reads input again. It gives it back through XCB, so a grab the X server
  refuses reaches the hook's log rather than the game's X error handler. A grab is kept per X
  connection and dropped when that connection closes. `XCloseDisplay` is not taken over: with it
  taken over, Proton's start under NVIDIA's GLX library called it without end and never went on.
- Pointer crossing events are held too: Wine turns an EnterNotify into a mouse move.
- A game that asks the X server for detectable autorepeat gets a held key's repeats as presses with
  no release between. So a repeat dropped while the overlay is open never holds back the release of
  a key the game saw go down, or that key sticks down in the game.
- Proton's Wine, and builds that carry its patches such as wine-cachyos, read raw input for the whole
  prefix in explorer.exe's desktop thread and send it to the game through wineserver. Upstream Wine
  reads it in the game's own thread while the cursor is clipped. So the hooks of one prefix share the
  open overlay through a file named by the prefix's device and inode, as wineserver names its own
  folder, and every other process of the prefix holds raw input while it is set. Window events still
  go to the window's own process, so only raw input is held there.
- A game that ends or crashes with its overlay open releases the prefix's raw input: the holder is a
  process id with its start time, which a later process given the same id does not match, and the
  other processes check it at most every 100 ms and clear a holder that is gone.

## Second GPU

- Every shared buffer ends in padding and every copy is rounded up to a whole block: RADV's compute
  copy (Mesa at a51a418) reads past the end of its source, which faulted the GPU.
- When a hand-off fails after the head handed the game's frame on, no semaphore of the head is left
  for the frame without effects to wait, so it waits for the game's queue to drain first.
- Rows that run on GPU 1 after another GPU write their last row straight into the swapchain image
  where the device can view it in both formats, as the rows before any crossing do.

## Frame generation

- lsfg-vk stays a layer of its own. Its licence allows no derivatives, so its core is not linked in.
- MAKO stays a layer of its own too, and everything it exposes is driven from the overlay, as
  lsfg-vk is. Its Qt app, `mako-cli` and the Decky plugin stay optional.
- The overlay edits the one file each layer and its own programs read, by the layer's own rules. One
  file has two editors, and no second copy of the settings exists.
- Frame generation works the first time, with nothing configured by hand.
- Installed means the game's loader lists the layer. The loader also lists a manifest that is
  disabled or whose library is missing, and the game still runs, so loaded is read from the
  libraries the process has mapped.
- One frame generation layer per game: two in one chain would each generate frames from the other's.
  The choice lives in the vkDaedalus profile, and `vkdaedalus-run` loads that layer and keeps the
  other out with its `DISABLE_` variable.
- A new profile runs lsfg-vk when both are installed, so nothing changes for anyone until they pick
  MAKO: launch options that set `ENABLE_MAKO=1` without `DISABLE_MAKO` still get MAKO, as they did
  before the choice existed. A layer the profile names wins over them.
- Exactly one order layer is on in a game started with `vkdaedalus-run`. The two that put
  vkDaedalus first are keyed on the layer `vkdaedalus-run` names, never on a `DISABLE_` variable:
  the launch options can set those too, and `DISABLE_MAKO` from them once turned on the lsfg-vk order
  layer beside MAKO's.
- A `DISABLE_` variable does not say who set it, so `vkdaedalus-run` records the ones the game was
  started with before it sets its own. Only those are named as the reason a layer is out; one it set
  for the other layer leaves the profile's new layer to the next launch. A run started by another
  run, as a game by its launcher, drops the `DISABLE_` variables and the `ENABLE_MAKO=1` the outer run
  set and did not record: they chose the layer of the launcher's profile, not of the game's. An
  `ENABLE_MAKO=1` the outer run's caller set is recorded too and counts for the game.
- What a frame generation layer did is judged from its own log, its live status and how busy every GPU
  is, beside the layer's own measurement. Present counts alone mislead.
- `mako-launch` is not used: it replaces `VK_IMPLICIT_LAYER_PATH`, which drops vkDaedalus.
  `vkdaedalus-run` sets the one variable of it MAKO needs, `ENABLE_MAKO=1`.
- MAKO's Ultra performance holds for a whole process: it locks the flow scale, turns performance mode
  on, raises MAKO FG mode Quality and Balanced to Performance and, while Scaling is on, scales with
  MAKO Scaler whatever the method says. So the pages grey those by the Ultra performance the running
  process started with, and by the saved one while MAKO does not run the profile.
- MAKO's own layer never reads its Gamescope VRR choice: `mako-vrr-lease` applies it, a helper only
  MAKO's launchers start. So the page shows the choice greyed and starts no helper.
- MAKO follows a display refresh, compares its refresh threshold and sizes a supersampled surface
  only under gamescope, and with Display refresh on there it aims at the saved target only while
  gamescope reports no refresh. So the page greys those three outside gamescope and Target while
  Display refresh is on, and takes the target MAKO applies from its status file.
- The frames shown are timed by a counter layer below frame generation, since the layer above it
  sees only the game's frames. It stamps presents per device, not per swapchain: a frame generation
  layer may hand the game a swapchain of its own, and the device is the handle both sides share.
- The page asks for the layer once. lsfg-vk, MAKO with Lossless Scaling's model and MAKO with its own
  are one choice of three: each needs something else installed, and all three take effect at the next
  launch. MAKO's own editors call Lossless Scaling's model LSFG, so the entry is MAKO LSFG.
- Whether MAKO generates frames on the GPU its file names depends on the pair of GPUs and on the
  model, so the page offers the GPU and shows what took. MAKO LSFG gets a GPU picker that writes
  MAKO's `gpu` key in MAKO's own vendor and device form, or removes it for the game's GPU. MAKO FG,
  which started on no GPU but the game's, gets the picker greyed and an offer to clear a key that
  names another GPU. The page names the GPU in a row of its own: read from a tooltip alone, the page
  looked as if it lacked a GPU choice.
- Where MAKO generates frames is read from its status file, never from its settings: the GPU its
  applied profile names and the error it wrote. That GPU is matched by MAKO's own rule, so a name
  two GPUs share is claimed as either. The layer also reads the file without the overlay, at a low
  rate, and logs the claim when it changes, so every run records where its frames were generated.
- Every GPU of the instance has a number, a listed one its place in the profile's list and the rest
  the numbers after it, so a GPU MAKO names has a number before anyone lists it.
- What MAKO scales is read from the status file MAKO writes per swapchain, never from its settings:
  with Scaling on MAKO still scales nothing at factor 1 or for a game that asks for the window's full
  size. The file is named by the process and holds no swapchain handle, so the game's own is the one
  whose source or presentation size the swapchain has. No file is a state the page names and never
  reads as off. A file whose phase is failed for creating the swapchain means MAKO shows the game's
  own frames: the page says that, with MAKO's error, and never reads it as waiting for the next
  start.
- MAKO's status file says per swapchain whether frame generation is active, and names a reason only
  when it cannot run at all, which MAKO writes for a game drawing to an offscreen X11 window alone. So
  the page calls frame generation paused when the file says it is not active, and gives a cause only
  when MAKO wrote one.
- MAKO's status file has no field for its fall back from Lossless Scaling's model to MAKO FG. MAKO
  changes its model only at the start, so the page reads the fall back from the model the status
  file says is applied against the one MAKO's file named at the start.
- MAKO's power sets are read by MAKO's own rule from `/sys/class/power_supply`, the same check
  comparing it with MAKO's code, and the page names them by what MAKO switches on, plugged in or on
  battery, not docked or handheld.
- The loader keeps a layer's first placement and reads the files of one folder in no set order. So
  the default order layer turns itself off when the other order is asked for.
