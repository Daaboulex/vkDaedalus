# Testing

## Automated, run these

The flake checks run on every commit and need no GPU. The live command runs on
every Vulkan GPU the machine has, each inside a private session it starts for
that GPU: a headless weston rendering with its Vulkan renderer on the same
driver as the application under test, and an Xwayland nested in it. One lane
starts two more sessions of its own, a headless sway and a KWin with a virtual
output, and sends a Wayland game its input the way each compositor delivers it.
On a machine
with more than one physical GPU, whatever the vendors, each GPU is pinned for
its own run with the loader's `VK_LOADER_DEVICE_ID_FILTER`, for the application
and the compositor alike. Before any lane a GPU fails unless Vulkan lists
exactly that GPU, weston reports rendering on it and Xwayland has GPU access, so
no run presents across GPUs unnoticed. Each GPU must also load the layer from
the build under test, not an installed copy of it. Two identical cards cannot be
told apart by their IDs and are tested once. A GPU the kernel shows as a render
node that no Vulkan driver opens, such as an NVIDIA card whose driver and kernel
module disagree after an update, fails the run while the other GPUs are still
tested, unless driver manifests are named on the command line. The live command
also starts from an empty environment, keeping only `PATH`, `HOME`, `TMPDIR`,
the XDG home folders and its own `VKB_` paths, and every game it runs gets only
the variables that run names, so no session variable, such as
`MESA_VK_DEVICE_SELECT`, a global `ENABLE_VKDAEDALUS=1`, `LSFGVK_CONFIG` or a
locale, reaches a run. Nothing appears on the
desktop and the user's display is never touched, so it runs the same from a
desktop or over SSH.

| What | Command | Proves |
| --- | --- | --- |
| Build checks | `nix flake check` | Every invariant the layer relies on, each ablation-verified; includes a GCC and a clang build that refuse any warning, the wayland-1.20 header compile, the cache round-trip, and on x86-64 the 32-bit build |
| Unit tests | `meson test -C build` | Runs on any build, nix or plain meson: an AMD, an NVIDIA and a game-only GPU usage reading come out as the kernel or NVML gives them, each NVIDIA card by its own PCI address, every shader fixture compiles and survives the cache round-trip, a cache entry with one byte changed on disk is recompiled rather than trusted, a cached entry with no technique or no SPIR-V, a uniform outside its block, or a pass, sampler, storage or render target naming a shader or texture it does not have is refused, a cleared cache compiles again, Safe Anti-Cheat stops depth capture without erasing the saved setting and is on for any game whose own file does not say safeAntiCheat = false, whichever profile it runs, an added effect compiles in the background while the overlay keeps drawing, a folder is listed and a shader pack searched the same way, one no longer wanted goes no further, and one that is gone or may not be read is named and never ends the game, the layer loads in a program whose current folder was deleted or may not be read, a different build of the program never reads another build's entries, a header added earlier in the include search order or appearing where `#if exists` looked recompiles the effect, a compile and a load from the cache list a folder once however many names a shader looks up in it, a Wine or Proton game is named by its .exe however Wine rewrote its arguments, vkdaedalus-run names a game's command line the way the layer names its process and reads the effects-after-frame-generation choice from the profile the layer would run, a script, an AppImage and a wrapper bring the layer into every program they start but Wine's own, a Windows game into itself, its folder's programs and the one that drew the last time, a store it opens is left out until a profile is set for it, two games behind one wrapper are told apart by the files their commands name and no other argument is kept, the program that drew the last time the same files were started is found again, a program's first launch takes the profile set for the one that started it, a new Wine game runs the profile the shared Wine name runs, with Safe Anti-Cheat on, profiles from before they were shared move to profiles/ once, backed up first and named so no two programs' profiles collide, each program running what it ran with that profile's Safe Anti-Cheat, a second start changing nothing, a backup that cannot be written changing nothing, and a program starting while another moves them waiting for it, a renamed profile takes every game running it along and a deleted one sends them to default, a game's folder is found for Steam, Unreal and plain layouts and an anti-cheat's files in it are matched against SteamDB's FileDetectionRuleSets, the overlay's item map lists the items it drew and keeps the name given to one ImGui leaves unlabelled, a page's footer sits below a body taller than the page and a list ends above it, never over it, each status gets the badge tone and icon its state calls for, text, badges and buttons read at 4.5:1 in every colour scheme, with any accent, in KDE's own colours and on the panel at its lowest opacity over a white picture, a Next launch badge shows only while a change waits and leaves a row's controls ending at its right edge, the layer asks the device for a queue of its own only in a graphics family with room to spare, the ReShade key map is correct, an effect lists only its own preprocessor definitions, never one the layer sets from the swapchain, and offers the RESHADE_ settings it reads as global ones, a global definition in vkdaedalus.conf reaches every profile and a profile's own wins, a new profile whose name cannot be a file vkDaedalus reads back (a slash, an @, an =, a space at either end, . or ..) is refused with the reason and leaves no file, as is one that cannot be written, an empty or malformed global definition is refused, a parameter its definition hides keeps its saved value through a save while one reset to its default does not, a GPU's limits refuse a texture larger than it makes and a thread group or a dispatch larger than it runs, and hold a MipLODBias at its limit, an integer format is sampled and mipped from the nearest texel and a float format the GPU cannot filter goes unfiltered while one it cannot blit makes no mips, a GPU is named by vendor:device in hex with a PCI address for identical cards, every GPU of the instance but a CPU gets a number, a listed one its place in the list and the others the numbers after it, a row's GPU number applies to it and the rows after it, a malformed gpus entry keeps its place and a row past the list or a number outside 1 to 64 is reported, a profile's GPU list and a row's GPU number survive an overlay save, an edited GPU list replaces the saved one and a row put back on the game's GPU loses its saved number, the hand-off submits the head and every segment of the chain on its GPU's queue in order with their waits and fences, a segment back on GPU 1 mid-chain with no fence of its own, and on any failing step leaves the frame to the pass-through with the right wait, closes every fd an import did not take and puts a reset fence back signalled, a chain across two GPUs with each Vulkan call it makes failing once and junk left in the handle destroys only what was made, on the GPU it was made on, and leaves nothing behind, lsfg-vk's own file, read as lsfg-vk reads it, keeps every byte but the values the overlay changes, a file or a value lsfg-vk would refuse is refused with lsfg-vk's reason, the profile lsfg-vk uses in a game is the one changed, and lsfg-vk.dll is found in every Steam library Steam lists, MAKO's file the same way, every key of it read, refused with MAKO's message and written in place, in each power set, with its profile per vkDaedalus profile named, listed and renamed as lsfg-vk's and Lossless.dll found in every Steam library, a profile's frame generation layer is read and saved and a profile without one runs the layer installed, lsfg-vk when both are, a `DISABLE_` variable keeps its layer out when the game was started with it and not when `vkdaedalus-run` set it for the other layer, the place of either layer is read from the libraries below the layer, the order warning names vkdaedalus-run's order layers as the cause only in a game vkdaedalus-run started, the overlay docks at the left edge at every display size and scale, its parts apart and on the panel, the choices of two rows sharing a column start at the same place or a whole gap apart, and the HUD shows the game's rate and the frames shown, counted below frame generation where the present counter runs and marked ~ where estimated, GPU usage beside it with or without a frame time, each GPU numbered once effects run on several, with MAKO's Adaptive target, the estimate being the target or the reach of Max multiplier, whichever is lower, the three entries of the Layer choice write the profile's layer and MAKO's model into the power set the page edits and wait for the next launch only when the layer or the model differs from the one the run started with, MAKO's status file is read for the swapchain of this process and size and refused when cut short, Scaling counts as on only when that file reports it active, shows MAKO's reason when it reports it inactive and says there is no status file when there is none, and MAKO started for Lossless Scaling's model and running MAKO FG counts as fallen back, frame generation counts as paused when that file says it is not active, the target MAKO applies under gamescope is read from it, MAKO's rows grey by gamescope, Display refresh, Cadence recovery and the Ultra performance the process started with, a GPU other than the one MAKO started with waits for the next launch, the GPU MAKO applies and its error are read from its status file, a GPU MAKO's file names is matched by MAKO's own rule, by device name, by vendor and device in upper-case hex or by PCI bus, device and function in decimal, and what MAKO does is claimed as generating on the game's GPU, generating on another GPU named by its number, or on both of a pair that rule cannot tell apart, or naming another GPU while it generates none, with MAKO's error, and that status is read without the overlay once a swapchain has presented 120 times and every 600 presents after, a claim of generating is a green badge naming the GPU and one of generating none a red badge naming it, a Wayland driver loaded the way Wine loads winewayland.so has the listeners it adds at its start wrapped by the input hook, which keeps presses, motion and the wheel from the game only while asked and lets releases through, the X11 input hook drops a repeat of a key the game saw go down while the overlay is open and still lets that key's release reach the game, every technique of a file in the chain gets a row after the file's last row, off, a hidden technique takes no row unless every technique of its file is hidden, and Up and Down step past hidden rows, one mouse sample serves a whole frame,, each save that changes the profile keeps one Undo step, the newest taken back first and at most 50, and Undo's words name each setting it puts back, and the frame statistics and every worked example in LATENCY.md come out as the text says, a game's launch options get `vkdaedalus-run` directly before `%command%`, behind every other wrapper and inside gamescope, and lose only it and its own profile option again, while the word inside a quoted value, behind the command or as part of another program's name is left alone, and in a Steam folder made for the test the games of every library are listed without Steam's tools and its redistributables, several are switched on in one write to the newest account's `localconfig.vdf` with every other byte kept, Windows line ends included, switching off gives the file back byte for byte and the file as it was is kept beside it, and a running Steam, a `vkdaedalus-run` in no folder of `PATH`, a read-only file, a file cut short, an app that is a tool and a Steam in a sandbox are each refused with the reason and nothing written, and in folders made for Lutris, Heroic and Faugus Launcher the installed games are listed with the wrapper each starts with, its own or the one it follows, several of them and of two launchers are switched on in one call behind that wrapper with every other line of their files kept, switching off gives a file back as it was and lets a game follow the shared wrapper again, a copy of each file is kept beside it, and a running Heroic or Faugus Launcher, a prefix that ends inside a quote, a file that is broken or laid out in a way that cannot be edited and a launcher in a sandbox are each refused or named with the reason and that file not written, while a Heroic that crashed counts as closed and a game that cannot be written leaves the ones that were told, and the record of a run names a Wayland surface a Wayland window, an X11 surface an XWayland one where the X server has the XWAYLAND extension or an input device named as Xwayland names its own and an X11 one otherwise, reads back as written, is not written again for the same run and is replaced by a run on another window system, and the game of a run is the one its launcher names in the environment, Steam's app id unless umu set it, Heroic's, Faugus Launcher's or Lutris's own name for it, while a 0, a shortcut's number and a name with a line break name none, and an effect whose saved file is gone is looked for in the shader folders under that file's own name before the effect's, so a second instance of an effect runs from its file again, the earlier folder winning where two hold the name, the games of the launchers are joined with the recorded runs into rows, a game with every program that ran as it, each with its window system and the profile it runs, a game that never ran with none, and a program whose game is not listed or that no launcher started by itself, two running games that each save a setting keep both and each follows what the other saved without losing a choice of its own not saved yet, and a profile made ready for sharing holds no GPU and no folder of the machine, names each effect's file alone and lists those files, while receiving one names each file where it lies on this machine, lists the files it does not find and leaves an effect naming a built-in type as it is, and an effect whose file name holds a space or a `#` comes back from a saved or a shared profile under its own name, with its file, values and definitions, and with every effect after it; and the overlay's colours are converted for the swapchain's format and colour space: as they are in sRGB, to linear values for a format that encodes sRGB on write, scaled to the SDR white in scRGB and to PQ in HDR10 |
| Shader corpus | `nix flake check` | Every shader in the packs of ReShade's official index, pinned in `test/shader-corpus.lock.json`, still compiles through the layer's own compile and acceptance rule (so a shader the layer refuses, one with no technique among them, never counts as compatible), the SPIR-V it emits is valid, and no verdict drifted from `test/shader-corpus-baseline.txt` (checks.shader-corpus-matches-the-baseline) |
| AMD's, Intel's and NVIDIA's open driver, without a card | `nix flake check` | On Mesa's RADV for seven AMD GPU families from an RX 580 to an RX 9070 XT and the Steam Deck's, on Mesa's ANV for five Intel ones from Skylake to Arc Battlemage, and on Mesa's NVK for four NVIDIA generations from Turing to Blackwell: the layer builds a built-in and a ReShade effect of every kind the live fixtures hold, compute, textures, uniforms and a LUT among them, and presents frames through them, with no error or warning of its own and none from the Khronos validation layer under it, synchronization validation on. Mesa's drm-shims stand in for the cards, so each driver reports that GPU's formats and limits and compiles every pipeline with its own compiler. A stand-in draws nothing: what a frame looks like on a card, a compositor's handling of its buffers and anything of NVIDIA's own driver still need the card (checks.amd-driver-runs-the-effects-without-a-card, and the same for intel and nvidia) |
| The shader corpus on those drivers, without a card | `nix flake check` | Every shader of the pinned corpus, one of each name, is loaded into the layer, ten to a chain and with Safe Anti-Cheat off so the depth effects build too, once on Mesa's software driver and once each on the oldest and the newest stand-in GPU of the maker. The check refuses when the maker's driver builds fewer effects than the software driver, and when the layer logs an error or a warning there that it does not log on the software driver, so a format, a limit or a pipeline that only that driver rejects shows without the card. The shader folders are the ones the layer's own scan finds in the packs, and those outside a pack's Shaders folder that hold a shader; the check refuses when the layer finds no file for one. It proves that the effects build on the driver, not what they draw (checks.amd-driver-builds-the-corpus-without-a-card, and the same for intel and nvidia) |
| lsfg-vk's file | `nix flake check` | The Frame generation page reads, writes and finds lsfg-vk's file as lsfg-vk's own code does, built from lsfg-vk's current source (the flake input `lsfg-vk`, which moves with every lock refresh): every edit the page writes reads back with the same values in lsfg-vk's reader, every file lsfg-vk's writer produces reads the same in the page, each hand-written file in `test/lsfg-config/files`, refused ones included, gets the same verdict and values from both, and both pick the same file path, the same profile for a program and the same lsfg-vk.dll in every environment the check sets, and know the same names for every choice, and lsfg-vk's own parser refuses a `gpu` key in `[global]` and in a profile while it reads the same file without one (checks.frame-generation-file-matches-lsfg-vk) |
| MAKO's file | `nix flake check` | The Frame generation and Scaling pages read, write and find MAKO's file as MAKO's own code does, built from the MAKO release the flake input `mako` pins: every edit the pages write reads back with the same values in MAKO's reader, in each power set, and so does MAKO's own rewrite of it, each hand-written file in `test/mako-config/files`, refused ones included, gets the same verdict, message and values from both, and both know the same names and limits for every choice and pick the same file path, the same profile for a program and the same `Lossless.dll` in every environment the check sets, and the same power source for every fixture `power_supply` tree; and the status file MAKO's own publisher writes for a swapchain, scaling, not scaling with its reason, fallen back to MAKO FG, and with frame generation active or unavailable with its reason, is found by its process and its size and read back with the same values (checks.frame-generation-file-matches-mako) |
| Lutris's files | `nix flake check` | 400 game files written by PyYAML, which Lutris writes and reads its files with, holding quotes, line breaks, other alphabets, long lines, nested settings and empty sections: read again by PyYAML each has `vkdaedalus-run` behind its own command prefix and every other value unchanged after switching on, and its own prefix again after switching off, and only a prefix no shell can split is refused, its file untouched |
| `vkdaedalus-run`'s layers | `nix flake check` | For a profile running each layer, in each order, with lsfg-vk, MAKO, both or neither listed and with the variables a game may be started with: the game gets the profile's frame generation layer and its order, the other layer kept out, exactly one order layer on, the present counter's folder first in `VK_ADD_LAYER_PATH`, the `DISABLE_` variables it was started with recorded apart from the ones `vkdaedalus-run` sets, and MAKO's profile for the game written before it starts, with frame generation off, while one kept out by the launch options gets none (checks.run-loads-only-the-profiles-layer); each order layer names its two layers in its order, and the two that put vkDaedalus nearest the game name the present counter third, below frame generation (checks.order-layers-name-their-layers) |
| The application | `nix flake check` | The application builds without the layer, and its models, run without a window on a home made for the test, list a Steam game with the program it ran as, its window system and its profile and a program no launcher started by its name, give a program a profile or none in the file the layer reads and follow a renamed profile, export a profile without anything of the machine, import one under a new name with its effect files found in this machine's shader folders, and refuse a name that exists, a file that is no text, one larger than any profile and one that is not there with nothing made. A click and a key switch a game through the real window, drawn as on Plasma, on GNOME and on a desktop without a sheet, and so are a search, every game switched on and undone, a profile picked, made, renamed, deleted, exported through the save dialog and imported through the open dialog, a profile a game made while the window is open listed with every other pick left as it was, a dialog left with Esc, the colours, the accent and the shape picked and kept, the overlay's key, colours, accent, HUD and launch notice picked and saved to the file a game follows, and the window closed, with no Qt message in any of it. The desktop's dark, accent and contrast settings are read from a portal on a private bus, followed when they change and when the portal answers late. A sheet with a missing, repeated, unknown or senseless line is refused. Every page of the installed application opens on the three with no message |
| Packages on other distributions | `.github/workflows/distro-matrix.yml` | On Arch, Debian, Ubuntu and Fedora, each in its own container, the packages from `packaging/` build with their unit tests, install with no build dependency left over, the installed application keeps its window without a display and names no missing QML module, the installed layer loads into `vulkaninfo` on the software driver, and uninstalling leaves no vkDaedalus file behind. It runs on a push to `main` or `testing` that touches what is packaged, and weekly, since a distribution changes with no push here. |
| USB input on a real seat | `nix build .#vm.usb-input` | In four virtual machines whose only input devices are USB keyboards and mice, which the guest's own device list must show, running sway, Hyprland, GNOME and a real Xorg server with a window manager, all on software Vulkan: keys, buttons and motion sent as those two devices, through the kernel and libinput, open the overlay over a game started with vkdaedalus-run, move the overlay's pointer by what the mouse moved, reach the game not at all while the overlay is open and each again after it closes, judged by the same verdict the live lanes use, and the layer records the game as an x11 window under Xorg and a wayland window under the others, whose compositors each report the display's fixed refresh rate to the overlay |
| Games switched on in real launchers | `nix build .#vm.launchers` | In a virtual machine without network, Lutris, Heroic and Faugus Launcher as nixpkgs packages them each list one native game, `vkdaedalus-games` lists the three and switches them on, each launcher then starts its game, which draws on software Vulkan with the layer loaded, and the layer records it as that launcher's game; with Lutris open its game is switched off and keeps its own prefix, with Heroic or Faugus Launcher open the switch is refused, and with both closed it works. The launchers share one time limit, so a slow one takes what a quick one leaves, and a failure prints every log in full. No game in it needs Wine, Proton or a store account |
| Live, on every GPU | `nix run .#live` | Per real GPU, with the Khronos validation layer (synchronization validation on, what shaders read included) under the layer and its errors and warnings counted only when absent from a run without it: a real application loads the layer, applies a chain of the CAS, SMAA and LUT built-ins and five compiled ReShade effects (compute and per-frame uniforms included) and runs warm from the disk cache, drawing no overlay frame and taking no GPU timing nobody asked for; nothing is written outside the XDG directories; the layer survives a mock frame-generation layer that copies lsfg-vk's present behaviour, above and below it; it presents under Wayland, X11 xcb and xlib, and gamescope where gamescope runs, and records each of those runs in the state folder with its window system, wayland under Wayland and xwayland on the session's Xwayland, and with the Steam game where `SteamAppId` names one; its configured overlay key, pressed over XTEST, opens the overlay and the overlay draws under validation; in a sway session and in a KWin session, each checked to composite on the GPU under test and set to a German keyboard layout, with every key, button, pointer move and wheel step sent as the compositor's own input (a virtual keyboard and pointer in sway, KWin's fake input in KWin), the overlay key opens the overlay over a Wayland game, a Wayland game started with vkdaedalus-run, once moving its pointer freely and once holding it locked, reads no key, button or motion while the overlay is open and each again after it closes while the overlay's pointer moves by what the mouse moved, and a profile named by typing in the overlay gets the letters that layout types, clicked through the menu, the field and Create at the place the compositor gave the window; where the GPU's graphics family has three queues, a game that submits on one from another thread while it presents on the other gets the layer's submits on the queue it presents on, validation clean; the overlay draws on two swapchains of one device, an 8-bit UNORM and an sRGB one presented in turn, validation clean; the open overlay holds the pointer, and moving the input focus away from the game closes it and lets the pointer go, and a game started with vkdaedalus-run that reads input as Wine does (core and XInput2 raw events through Xlib, the pointer through XQueryPointer, re-centred every frame with XWarpPointer) and holds its own pointer grab, alone and with a stand-in for Steam's overlay preloaded before the hook, which hooks XGrabPointer, XUngrabPointer and XCloseDisplay, passes each on to the next definition and answers dlsym for them with its own, through libX11's handle too, reads no key, button, motion, raw event or pointer move while the overlay is open, its warps never move the overlay's pointer, and it reads every kind again once the overlay closes; on x86-64 a Windows program under upstream Wine and under wine-cachyos, whose explorer.exe reads the raw input of the whole prefix as Proton's Wine does (whose own seccomp filter at times kills it at start with SIGSYS, so a Wine start that fails before the probe's window shows is made again, at most three starts in all, and each failed start is named in the verdict), started with vkdaedalus-run, reads no window message, raw input, GetAsyncKeyState key or cursor move while the overlay is open, whether it polls GetCursorPos (which Wine answers from the X server once the cursor is still for 100 ms) or clips the cursor and re-centres it with SetCursorPos every frame, its re-centring never moves the overlay's pointer, and it reads every kind again once the overlay closes, and one that clips the cursor to the one pixel at its centre, as a game with a locked camera does, leaves the overlay's pointer free to move while the overlay is open and holds the pointer in that pixel again once it closes; the effect toggle key turns the effects off and on, and the reload key (named in lower case in settings.conf, as any key name may be), an edit to the config the layer watches, an edit to its `effects =` line that adds an effect and emptying that config each rebuild the chain exactly once, the added effect built and the image pool grown for it, the empty file keeping the previous settings, and the reloads add no shader cache entry; a disabled effect stays out of the chain, an effect whose saved file is gone runs from its include folder and the log names both, a chain longer than the effect limit runs only the effects within it and names the rest left out, a 1 MiB VRAM limit is reported once and refuses nothing, an overlay left open with input blocked releases it when the game exits, a program set to none runs no surface, swapchain, present or depth hook, a Windows program outside the folder of the game vkdaedalus-run named runs no swapchain or present hook and is recorded as left out until a profile is set for it, a program a script starts runs with the layer and the second start of that script reads that program's own profile, a home in the layout from before shared profiles moves to profiles/ at the first start with a backup and runs what it ran, depth capture feeds a DEPTH-semantic effect, a new game with depth capture on gets Safe Anti-Cheat by default, captures no depth image and leaves a depth-reading effect out of the chain without the overlay ever opening, of one file's two techniques Safe Anti-Cheat leaves out only the one reading depth while the other runs, a technique marked enabled runs although disabledEffects names it, a hidden technique runs while listed, a file's techniques the profile never listed join off, and a technique's timeout switches it off and rebuilds the chain without it, a game whose folder holds an anti-cheat's files keeps Safe Anti-Cheat on although its profile turns it off, two effects share one generated texture while an incompatible redeclaration is refused and a storage writer gets its own copy, a device made and destroyed with the application's own allocation callbacks, with a transient depth attachment made under depth capture, stays validation clean, a device asking for no graphics queue is left alone with an info line, has a depth image bound with vkBindImageMemory2 captured like one bound with vkBindImageMemory, and gets the application's VkPhysicalDeviceFeatures2 back as it was given, an application's own mutable-format swapchain with a one- or two-format list stays validation clean and gets its list back unchanged, a swapchain on a queue family without graphics (where the GPU has one) is left alone, textures declared in the packed, 10-bit and integer formats with mip chains (one too long) and 1D and 3D textures sampled and stored as declared, with integer mip levels and an integer sampler asking for linear filtering taken to the nearest texel, reach Vulkan valid while an unknown format and an image file for a 4x4x4 texture are refused and a uniform asking for a source the layer does not provide is reported, a texture larger than the GPU makes, a compute thread group larger than it runs and more groups than it dispatches each leave that effect out on that GPU with the reason while the rest of the chain runs, an inverted LOD range is refused, a MipLODBias beyond the GPU's limit is held there and reported, and a resize with the overlay open keeps it drawing, a swapchain replaced at the same size gets its effects at once with no plain copy, each debounced rebuild after a resized swapchain rebuilds only that swapchain and never one a newer swapchain retired, though the game keeps it alive, and on two swapchains of one device destroying a depth image no effect reads re-records nothing while destroying the one the effects read re-records them; a game that exits with its swapchain alive, one that exits while another of its threads presents and one that destroys its swapchain after main returned each end as cleanly as without the layer; the overlay is driven with the mouse through its item map (`VKDAEDALUS_UI_MAP`): the game's environment holds the variables its run names and no other, the overlay opens over the whole frame though imgui.ini holds a window saved 400 px wide, a click from Settings to Performance draws every enabled item of the Performance page at full opacity in every frame of the half second after it shows, every profile is listed with the number of games that run it and none greyed, and a profile file still saying safeAntiCheat = false runs with Safe Anti-Cheat on, an effect the GPU cannot run is listed as left out on this GPU, the Safe Anti-Cheat checkbox saves both ways into the game's own file and never into the profile, an expanded effect row is removed with no ImGui error, each technique of a file has its own row labelled with its ui_label or name and a hidden one has none, a row's `...` menu binds a key that is saved, shown on the row and turns the row off while the overlay is closed, a technique row moves and Remove takes every technique of its file, added effects join after their background compile, with a global definition set and nothing compiled under the layer lock, and are saved with no other edit, a definition switched on in an effect's Definitions and applied brings up the parameter it gates, the footer saying Waits for Apply until it is applied, with an lsfg-vk the game's loader lists and an lsfg-vk file already holding another game's profile, the Frame generation switch leaves the file as it was while lsfg-vk.dll is nowhere lsfg-vk looks, then adds the lsfg-vk profile of the profile the game runs, listing the game, in the swapchain's colour space, keeps every byte the file held before through every change, and switched off keeps the profile at multiplier 1, and its "Effects after frame generation" box saves into the profile the game runs, a new profile takes the game out of the old profile's lsfg-vk list, vkdaedalus-run sets VKDAEDALUS_AFTER_LSFGVK=1 for a game whose profile asks for it and clears it for one without, though that game was started with it set, and with lsfg-vk installed lists a game with no lsfg-vk profile in the one of its vkDaedalus profile at multiplier 1 before it starts but adds none while lsfg-vk.dll is missing, `vkdaedalus-run --profile` brings a game set to none back and `vkdaedalus-profile` prints and sets a game's profile, refusing one that does not exist, vkdaedalus-run puts its two order layers before every other implicit layer folder, and with lsfg-vk named they put it where the profile asks, with the present counter directly below lsfg-vk or MAKO when the effects run before it and not loaded when they run after, and with lsfg-vk at 2x the layer reports the frames shown as measured at about twice the game's rate, the lsfg-vk named with `--lsfg-vk` loads and reads the file the overlay wrote with no configuration error, the open overlay keeps the game's input with no setting asked for, a new profile is made and switched to, then deleted and switched away from, no compile runs under the layer lock across those switches, the added effects and the definition edit, the shader test completes while the game draws and the Performance page opens, the GPUs page draws a usage meter for every GPU whose driver reports how busy it is, and a video memory meter for every GPU that reports its memory, and a run with VKDAEDALUS_CONFIG_FILE set offers no profile menu, whose choices it could not keep; separate runs then drive every other control a user can reach and read its effect back from the file or log line it changes: the Settings page (each switch, the log level menu held while VKDAEDALUS_LOG_LEVEL sets the level, the limit, the auto-apply delay, an accent of one's own that is there again at the next start, a scheme and an overlay key another program writes while the game runs, the three key bindings, none of which runs on the press that binds it, and a key another action uses refused, and Per-effect GPU timing on the Performance page), the debug window (its trees, the Frame path and Paths tabs, filters, search, Clear, and Export writing one report to the download folder), the HUD drawn once the overlay closes, a colour scheme picked and saved, a setting changed from its default marked and set back by its mark, the Shaders page (Browse into a folder, up and out again, past one it may not read, a folder of 5000 with only the rows in view drawn, a pack picked there and found with its folders at once, Rescan all, which names a pack folder it may not read and goes on, each folder's X, a pack folder's X taking the folders found in it along, Clear compiled effects, the test's result lists), the Effects page's other controls (its definitions for every effect added, refused, reset and removed, a row's `...` button moving it down and back, Undo then putting the rows back to before the last move with the layer reloading them, and Ctrl+Z to before the move before it, the effects switch, a row's checkbox, saved though the overlay closes at once, Reset to defaults, Insert effects here, Half precision, drag to reorder, the none profile asking first, then turning vkDaedalus off in this run so the game rebuilds its swapchain and keeps its own images, and the overlay key bringing it back, a profile two games run renamed with both games moving along, a profile picked with Apply automatically off building its chain without Apply, both popups' Cancel, Add effects' x, an effect whose name is longer than its row chosen and taken out by its x, Cancel, keys typed while the overlay is hidden kept out of its search and its greyed entries at the limit and for a depth effect) and a parameter editor of every type with its default mark, a click on a parameter's shown value opening it for typing, and a pack's parameters: a category, a closed one opening, a hidden parameter and the author's text taking no row, the text behind an i, a radio's choices, a value with units and a colour typed into its picker, Frame generation's multiplier, flow scale (typed values beyond either end saved as that end), performance mode and colour space, its library picked in another folder, and the GPUs page's Up, Down and Remove, an effect sent to GPU 2 from its button under GPU 1 on that page, and frame generation listed under the game's GPU there while lsfg-vk is on; a shipped anti-cheat shows the Safe Anti-Cheat checkbox greyed; the screenshot layer under the layer reads a presented frame, which must carry a solid-fill effect's colour, also behind an effect that never writes the back buffer, and must show the third of three textures an effect samples while skipping the second, and a compute pass must read what an earlier pass wrote to the back buffer, and a pass naming RenderTarget1 but no RenderTarget0 must draw to the back buffer as ReShade does, a pass that discards, blends, masks, tests the stencil, writes its own depth or no colour, clears first or draws nothing must leave of the picture and of its texture what ReShade leaves, each render target must blend by its own state, what a vertex or a compute shader reads must be waited for, a compute pass must sample what another one wrote and get the mip levels of its own texture made, a pass after the last screen pass must read the finished picture, and a global definition in vkdaedalus.conf must reach the compile and pick the colour an effect presents while an empty one is ignored and the effect keeps its own default, and a parameter behind a saved definition must present its saved value; with the overlay open over a solid fill, the centre of the frame shows the overlay rather than the fill; upstream-style casSharpness, dlsSharpness and dlsDenoise in vkdaedalus.conf must change the presented frame's variance the way they should; a render target written with GenerateMipMaps = false must keep its lower levels untouched, and the solid-fill, texture, compute, mip and render-target frame checks each run again on the warm shader cache their first run wrote and must read the same colour; a timer uniform with an initializer must change between frames 30 and 60; with the layer's mapped memory poisoned by the fault layer, a uniform without an initializer must present its configured value and a uniform nothing writes must read zero; a fault-injection layer under the layer fails each Vulkan call the layer makes, one call at a time, leaving junk in the handle of a failed create call as Vulkan allows (a failed uniform-buffer map must put a pass-through in that ReShade effect's place), and each time the application runs on with validation clean and the failure reported, and the overlay key never grabs input for an overlay that cannot draw, and a single vkQueueSubmit or vkWaitForFences the layer makes failing once (the first frame's effect submit, the open overlay's submit, the first texture upload's wait and the first frame's wait, each reported as that call) leaves the application running all its frames with validation clean and the failure reported, and a reload whose first command buffer allocation fails still puts every presented frame through the layer, and on a device that does not offer VK_KHR_image_format_list, or one that does not offer VK_KHR_swapchain_mutable_format so the layer takes its transfer path (each hidden by the fault layer, which also refuses a device asking for it), every frame still goes through the layer with validation clean, and with linear filtering of a float format hidden by the fault layer, an effect that samples it and makes its mip levels runs them unfiltered on that GPU and says so; with every driver's GPUs in the instance and no device filter, the game's device list, its order and its default pick are the same with the layer as without, before and after it presents, also with a profile that assigns a row to GPU 2, and the game's device enables the sharing extensions only for such a profile or names what it lacks; a GPU 2 the instance lacks is refused once, and where the machine has a second GPU the layer makes a device on it through the loader's callback, once, and closes it with validation clean, for MAKO FG and, where Lossless.dll lies beside the lsfg-vk.dll named, MAKO's Lossless model, with the game on one GPU and MAKO's gpu set to each other GPU in turn, MAKO either generates frames there or refuses, as its log, its status file sampled while the game runs and every GPU's busy readings show, and vkDaedalus's log, with its present counter below MAKO, says the same, while the same file without gpu generates frames on the game's GPU, and a chain whose last row runs on that GPU presents the same frame 120 as on the game's GPU alone (solid_fill then invert_input, 191 127 64), validation clean, one failed wait for GPU 2's previous frame, injected by the fault layer on that device alone, moves the rows to GPU 1 until a reload instead of rebuilding onto GPU 2 every frame, the row menu moves that row to GPU 1 and back to GPU 2 while the game runs, each choice rebuilding the chain, a chain that goes to GPU 2 and comes back to GPU 1 mid-chain and, where the machine has a third GPU, one crossing GPU 2 then GPU 3, each present the frame their rows make (64 128 191 after two inversions), and with a row on GPU 3, Up on the GPUs page keeps that row on the same card as GPU 2 and Remove then saves it on GPU 1; on a session of weston's GL renderer that offers HDR colour spaces, a frame of known values presented in sRGB on a 10-bit and on an sRGB format, in HDR10 and in scRGB reads back as presented through each built-in effect, those that would cut an HDR value left out by name, and the overlay's white and its accent come out at the level the HDR brightness setting names, its default and 100 nits, against the same colours read in sRGB; and the per-frame cost and queue-wait figures are printed, where the machine has a second GPU also the cost of a 3840x2160 frame whose middle row runs on GPU 2 and last row back on GPU 1 against the same rows on GPU 1 alone, the layer counting one present interval fewer than the presents a counting layer above it times on the same clock and summing them to within 2 ms plus 0.1% of that layer's span, and the cost of the HUD, of the launch notice while it shows and of none in this run are measured. Software drivers and drivers with no device are listed and skipped, a machine with no real GPU fails, and so does a GPU on which no lane recorded a result |

The two tests named `.#vm` boot virtual machines, which needs KVM. CI has it on x86_64-linux only, so
`nix flake check` holds them there. On aarch64-linux run them by name before a push that touches input or a
launcher.

Pass driver manifests as arguments to test only those, for example
`nix run .#live -- /run/opengl-driver/share/vulkan/icd.d/radeon_icd.x86_64.json`.

On a machine with one GPU, Mesa's software driver stands in for GPU 2 in the
offload lane where it is installed: the fault layer describes it to the layer as
a GPU, since the layer itself never offers a software renderer. Frames then
cross to it and back as they do between two GPUs, and only the case that
measures the crossing's cost is skipped, as its speed says nothing about a GPU's.

`nix run .#live -- --parallel` runs the lanes side by side: every driver and
GPU it would test at the same time (two drivers for one GPU, like two Mesa
installs, share that GPU), and the lanes of one GPU beside each other, as many
at a time as the cores and the memory still free when each one starts allow.
The measurement lane runs after them, alone and one GPU at a time, so its
figures are not shared with another run's load. Each lane keeps its own
compositor, runtime folder, X display (picked by Xwayland itself, so two
sessions cannot take the same one), work folder and processes: a lane reads
only the game process carrying its own HOME. The run fails if a file appears at
the top of the work folder outside the runs' own folders, and a lane that ends
before it kept a result fails by name. The default stays one lane after
another. In either mode, a failing command that ends the run, one GPU's lanes,
one lane or a step running beside the game names itself and its status, so the
cases it cut short are not mistaken for passes.

A game a driver clicks through runs until that driver has made its last step.
The suite then asks the game's window to close and reads the game's own exit,
so a game that draws slowly is never cut off as hung. A game still running 60
seconds after that request is the hang, and the run says so.

Every result line ends with the seconds its case took, in brackets. A step a
driver made carries the time since the driver's step before it.

A lane that passed on a GPU is not run again while everything it reads is byte
for byte the same: the built layer, the test helpers, the lane's own script
with every function it reaches, the suite's shared part with its fixtures and
the programs it runs, the GPU's driver manifest with the library it names, and
the options with the layers they name. Its line then reads `REUSE`, and the
run's last line counts the lanes that took a recorded pass. A lane that fails
loses its recorded pass. `nix run .#live -- --plan` runs nothing and lists,
for every GPU, each lane as `reuse` or as `run` with what changed.
`nix run .#live -- --all` runs every lane whatever was recorded. Nothing is
reused in a run through `scripts/live-host.sh`, with `--proton`, `--steam` or
`--gallery`, or with a layer or driver whose library cannot be read by the
path its manifest names. The passes are kept under the cache folder, in
`vkdaedalus-live-passes`.

A run starts only when the folder it writes its logs to, `TMPDIR` or `/tmp`,
has room for a full run's logs on every GPU it tests. A run that lacks the room
says so, lists the folders earlier runs kept there with their sizes, and runs
nothing.

`--gallery <folder>` keeps what the overlay showed. On the first GPU, or the
one `--gallery-gpu <number>` picks, the UI and offload lanes save each overlay
state they reach as a PNG of the whole game window: the Effects page, the
profile menu, an applied definition, a row's
menu, Add effects with a search typed, the new, rename and delete profile popups,
the shader test, an open effect of every parameter type, a pack's grouped
parameters, Settings, the HUD menu, the Frame path tab, Performance, the GPU readings, Settings over a
1024 by 768 game, Frame generation switched on, the GPU
menu and the GPUs page, then Performance and the GPUs page again with
Per-effect GPU timing on and a row on GPU 2, the MAKO page's states and the
Scaling page, each state of the two layers, the rail on each display
shape and, with `--mako`, every page and the HUD of a game that runs everything
at once. Each run replaces the folder whole
and names any state it did not reach. On that GPU the fault layer sits under
every other layer and gives each GPU a neutral name, so no picture names the
machine it was shot on; a run whose game or layer was told a real name fails.

Every state those lanes reach is checked, with or without `--gallery`: a page
that scrolls or that Shift and the wheel can push sideways, a control off the
kit heights or outside its window, two neighbours on one line almost aligned or
closer than 24 and neither 8 nor 16 apart, words that run under a control or
over other words, a menu over the item that opened it and a page with no footer
each fail the state. The Performance, GPUs and Frame generation pages are also
drawn at the sizes of 1080p at 125% and 1440p at 150% (84% and 75% of the
1280x720 window), where a body that scrolls fails, with one GPU, a chain on two
and a chain on three; at 1280x720 the plot, the timing switch and every GPU row
must stay in view.

`--lsfg-vk <manifest>` names an installed lsfg-vk by its layer manifest,
VkLayer_LSFGVK_frame_generation.json. The UI lane then runs it on the
lsfg-vk config the overlay wrote and fails when it refuses the file, which
checks the files against lsfg-vk itself, not only its documented keys.
Without it that case is skipped.

`--lsfg-dll <dll>` names Lossless Scaling's lsfg-vk.dll as well. With both,
the frame generation lane runs vkcube under the real lsfg-vk at 2x with the
layer above it and below it, and the offload lane runs it with cas on GPU 1
and smaa on GPU 2 in both orders: every run must make lsfg-vk's device,
swapchain and pipeline with no lsfg-vk warning, present once per game frame
with the layer above and twice with it below, and add no validation report to
a run of lsfg-vk alone; with lsfg-vk above the layer for a profile asking
effects before, the layer must warn of the order, and below it must not. With
`--mako` naming a MAKO build that has MAKO FG, the offload lane runs MAKO FG at
2x the same way with cas on GPU 1 and smaa on GPU 2 in both orders: the layer
must present once or twice per game frame, name MAKO's place, and add no
validation report to a run of MAKO alone. With any MAKO build whose model is
installed, that lane also starts vkcube through vkdaedalus-run with everything on
at once: MAKO generating at 2x and scaling, smaa on GPU 1, cas on GPU 2 and the
HUD. The rail must show both of MAKO's figures and no page may ask for
vkdaedalus-run. The frame generation lane then switches lsfg-vk while
vkcube runs cas, smaa and uniform_smoke, with one counting layer above lsfg-vk
and one below it: the frame generation key off and on, then lsfg-vk's file at
3x and at 1x. Each step must show 2, 1, 2, 3 and 1 frames for every frame the
game draws, within 15%, in both orders, and each step is listed as a MEAS line.

`--mako <manifest>` names an installed MAKO by its layer manifest,
VkLayer_MAKO_render.json. The UI lane then runs it on the MAKO file the
overlay wrote and fails when it refuses the file. The frame generation lane
runs vkcube under it: started with vkdaedalus-run for a profile running MAKO,
with the effects before and after it, the game must map MAKO's library and no
lsfg-vk (the one named with `--lsfg-vk`, else a pass-through layer the loader
would load in its place), run the MAKO profile vkdaedalus-run made before the
start and get the profile's order in the loader's chain, also when started with
`VK_IMPLICIT_LAYER_PATH` set, which makes the loader ignore `VK_ADD_IMPLICIT_LAYER_PATH`; with MAKO Scaler at
1.5x the game must draw at its 1280x720 window divided by the factor while
MAKO says it presents at the window's size, the Scaling entry of the rail must show those
two sizes, read from MAKO's status file, with the MAKO Scaler step in the run's
order and the GPU row on the page, a Sharpness set on the Scaling page
while it runs must reach MAKO's file and be rebuilt in place by MAKO, and
DISABLE_MAKO in the launch options must keep MAKO out though its order layer is
on. With Scaling on at factor 1 the rail must say MAKO does not scale, with
MAKO's reason, or, where MAKO has no MAKO FG and so keeps the game's own
presentation, that MAKO could not start, with MAKO's error; with MAKO's status
folder closed to it while it scales the rail must say that there is no status
file. Where MAKO has no MAKO FG, the
rail must say MAKO needs a model while
MAKO says it keeps scaling with frame generation off. Where it has MAKO FG,
the lane switches MAKO while vkcube runs cas, smaa and uniform_smoke, with one
counting layer above MAKO and one below it: its file at 2x, 3x, 4x and 5x, the
frame generation key off and on, then Adaptive aimed at 90 FPS. MAKO must
reload its file at every step, and a step MAKO says waits for the game to
rebuild its swapchain must get MAKO's request for that rebuild before it is
counted. Each fixed step must show its multiplier for every frame the game
draws, within 15%, Adaptive at least 1.05 and at most 3.45, and the layer's
frame rates must name Adaptive and its target, in both orders. In these runs and
in the one with everything on, four shown frames in a row are read back: one that
is a single colour, or nothing like the one before it, fails the case, unless MAKO
alone shows broken frames as well, which is listed as a MEAS line. With MAKO set to generate on another GPU, the layer's frame
rates must name its multiplier when MAKO's status says it generates and must not
when it says it does not. Every run is
validation clean against one of MAKO alone. For the Sharpness run and the
frame generation runs, that run of MAKO alone has the other layers, the file
and the frame count of the run it is compared with and takes the same steps,
its file edited where the overlay writes it or the key is pressed. The
Sharpness run has no counting layer, so nothing counts its frames: there each
step comes at the same time after MAKO first says it scales. Without `--mako`
these cases are skipped.

The UI lane also lists a MAKO and an lsfg-vk the loader lists and never loads,
so the overlay draws every state of the two layers with neither of them
running: MAKO alone, where every control MAKO reads in that run is driven and
read back from MAKO's file, and Target under Display refresh, the probe
interval without Cadence recovery, the refresh threshold outside gamescope,
what Ultra performance forces and Gamescope VRR, drawn only with
GAMESCOPE_WAYLAND_DISPLAY set, are checked greyed, both, lsfg-vk alone, neither, MAKO picked in a
run vkdaedalus-run started for lsfg-vk, and DISABLE_MAKO in the launch options
of a game whose profile runs MAKO. The one Layer choice is driven through each
of its three entries: lsfg-vk must write the profile's layer alone, MAKO LSFG
the layer and MAKO's Lossless Scaling model, with frame generation left off,
and MAKO FG the layer and MAKO's own model, on x86-64, where MAKO FG is
published; an entry must be greyed while its layer or its model is missing, and
marked yet selectable while only its DLL is, a Next launch badge must show a choice waiting for the next launch, and the body
of each layer must start with the GPU row. The lane also drives the rail with three and with four
sections above the fixed ones on 16:9, 16:10, 4:3, 21:9, 32:9, portrait and 800x600 displays. MAKO and
the page both read the power source from `/sys/class/power_supply` and neither
can be pointed at another folder, so which power set runs is proven by the MAKO
comparison check over fixture trees, not live; the lane ticks "Separate
settings on battery" after folding the sets only on a machine with a battery by
MAKO's rule, and elsewhere checks that the switch and the tabs are gone.

`--steam <Steam's folder>` alone checks the stand-in for Steam's overlay against
Steam's own overlay library: a library preloaded after each must find the same
definitions of the X11 functions the overlay takes over, through `RTLD_NEXT`,
libX11's handle and `RTLD_DEFAULT`, or the X11 lanes test against an overlay
Steam no longer ships.

`--proton <tool folder>` and `--steam <Steam's folder>` together name a Proton
compatibility tool and the Steam that holds the runtime its toolmanifest.vdf
asks for. On x86-64 the Windows program that clips the cursor to one pixel then
also runs under that Proton inside that runtime's container, started the way
Steam starts a game whose launch options are `vkdaedalus-run %command%`: Steam's
overlay library preloaded ahead of the hook, which hooks `XGrabPointer` as the
hook does. The overlay's pointer must move while the overlay is open and the
game's grab come back once it closes; a hook that calls Steam's `XGrabPointer`
back into itself hangs the program and fails it. Steam's overlay library needs
the libraries of Steam's own container, so where `steam-run` is installed the
whole start, `vkdaedalus-run` included, runs inside it. That container and
Steam's runtime each give the game a `/tmp` of its own, so the prefix and the
game's home sit in the run's folder under the user's cache, the prefix as
`compatdata/0`: Proton's fixes take the game's id from the prefix's path, as
Steam names it, and no game has id 0. Steam's runtime
makes the game's `XDG_RUNTIME_DIR`, where the hooks of a prefix share the open
overlay, only from the sockets of a runtime folder it can see, so the case runs
with the `XDG_RUNTIME_DIR` of the session that started the run, as a game Steam
starts does, and fails without one. Proton starts a
game through its own `steam.exe`, which hands the game no standard handles, so
the probe writes its lines with Wine's `__wine_dbg_output` straight to its
process's Unix stderr, where the layer's lines go too. It is a GUI program, as
games are: started there as a console program it gets a console window of its
own, and its game window never becomes the foreground. Without both options
the case is skipped, and a runtime or overlay library they do not hold fails it.

`--layer <manifest>`, as often as wanted, names another Vulkan layer a game
may run beside vkDaedalus, such as MangoHud or Steam's overlay. The layer lane
runs each alone first and leaves out one that fails on its own, then runs
vkcube with cas, smaa and uniform_smoke under vkDaedalus and every set of up
to three of them, lsfg-vk included when named, in every order on Wayland, the
pairs on X11 too, and all of them with vkDaedalus and lsfg-vk at every place.
A counting layer at the bottom gives what reached the driver; every run must
make the three effects, draw all its frames, present as lsfg-vk's place
implies, have vkDaedalus name that place, and log frame rates within 15% of
what was counted; on X11 the overlay must open and draw. Each run is listed as
a MEAS line, the data behind the verdict. Each X11 run starts on a fresh
Xwayland: one server for every lane ran out of Mesa's 32-bit address space
after many X11 layer runs and the lanes before them, and a server
that stops answering fails the case at once, with its log line.

A control read only when a game starts is tested over two starts. The UI lane
changes depth capture, the effects order and half precision, and each row must
show Next launch while its change waits. The next start must show depth capture and
half precision applied, depth capture tracking vkcube's depth image, and the
effects order still waiting, since only vkdaedalus-run applies it; Force vsync
and Keep swapchain image count, changed there, must show theirs waiting. The
offload lane lists GPU 2 in a running game's profile: the layer must say it
shares nothing until a restart, and the next start must run the row on GPU 2.
[What changes only at the next start](docs/limitations.md) lists these
controls.

To attach a run to a bug report, keep its logs and save what it prints:

```bash
nix run .#live -- --keep-logs >vkdaedalus-live.txt 2>&1
```

The file holds the PASS or FAIL table of every GPU and ends with the folder the
logs were kept in (`logs kept in /tmp/vkdaedalus-live.XXXXXX`). Pack that folder
with `tar -czf vkdaedalus-live-logs.tar.gz -C /tmp/vkdaedalus-live.XXXXXX .` and
attach both files. Without `--keep-logs` the folder is kept only when a lane
failed.

`nix run .#sync-corpus` pins every pack in the index to its current revision and
hash in `test/shader-corpus.lock.json`; it needs network access. The checks
fetch their pinned, hash-checked sources once and then run offline. A pin change
that moves a verdict fails the corpus check until the baseline is recorded
again, with
`cat "$(nix build --no-link --print-out-paths .#shader-corpus-verdicts)" > test/shader-corpus-baseline.txt`
and then `scripts/shader-support-table.sh`. Record only when every changed verdict is
explained in the commit.

## Other distributions

`nix run .#live` starts only nix-built programs, and those load GPU drivers
only from NixOS's `/run/opengl-driver`; elsewhere it stops and says so. On any
other distribution the same lanes run on the host's own programs: build the
layer with plain meson, then point `scripts/live-host.sh` at the build folder.

```bash
meson setup build && ninja -C build
scripts/live-host.sh build --keep-logs
```

It needs a C compiler with the Vulkan, xcb, X11 and XInput2 (libXi) development files, vkcube
and vulkaninfo, weston 14 or newer (for its Vulkan renderer), Xwayland,
xdotool and gawk, the Khronos validation layer and LunarG's screenshot layer,
and names whatever is missing. The Wayland input lane also uses sway,
kwin_wayland, wayland-scanner and the wayland-client, wayland-protocols and
xkbcommon development files, and skips by name what the host lacks. It builds the test probes and layers with the
host compiler, puts them and the layer under test in a folder under
`~/.cache` that it removes at the end, and runs the same script the nix
command runs, so every verdict compares a run with the layer against a run
without it on the same host tools.
