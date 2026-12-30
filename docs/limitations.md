# Limitations

## Known limitations

- vkDaedalus takes no screenshots, so a `screenshot` uniform reads false and a technique's
  `enabled_in_screenshot` changes nothing.
- Depth access depends on the game's depth format and layout.
- Depth capture assumes the game leaves its depth image in the depth-stencil attachment layout. A
  game that keeps it in the general layout, or in a separate depth or stencil layout, gives the layer
  a layout that disagrees with the real one, which Vulkan leaves undefined. The layer cannot detect
  this: covering every layout means tracking each transition the game makes, and a setting that asks
  the user to name the layout was declined.
- On a GPU without `independentBlend`, a ReShade pass that draws to several render targets uses the
  first target's blend state and write mask for all of them.
- The pixel shader of a ReShade pass drawn to the screen reads 0 as its own depth, where ReShade gives
  it what the vertex shader wrote, unless the pass blends, masks, clears first or writes its own depth.
- The packages for Arch, Debian, Ubuntu and Fedora hold the 64-bit layer alone, so an older Wine game
  that runs without WoW64 gets no overlay there. The flake builds the 32-bit layer as well.
- A game on Wayland needs `vkdaedalus-run` for the overlay to hold its input.
- An X11 game started without `vkdaedalus-run` that holds the pointer, as a Proton game does while it
  captures the mouse, refuses the overlay's grab. It keeps getting the input while the overlay is open,
  and the top bar says so.
- Where a driver gives no figure for how busy the whole GPU is, GPU usage is the game's own share of
  the GPU's time.
- NVIDIA usage needs `libnvidia-ml.so.1` (`nvidia-utils`).
- Upscaling is absent from the layer on purpose: it receives a frame already drawn at full size, so
  there is nothing to upscale from. Use MAKO's Scaling in a profile that runs MAKO, gamescope's
  `-F fsr` or Proton's FSR instead.
- MAKO FG, MAKO's own frame generation model, is published for x86-64 only. Elsewhere MAKO generates
  frames only with the Lossless Scaling model and `Lossless.dll`, and scales either way.
- Whether MAKO FG is installed is read beside the MAKO library the game loaded, so in a game started
  without MAKO the page cannot tell and does not say it is missing.
- GPU headroom is offered only on an AMD GPU: MAKO reads it from AMD's `gpu_busy_percent`.
- Frame generation runs on another GPU than the game's only with MAKO LSFG, and only between some GPUs. As measured,
  MAKO LSFG generated frames with the game on one of two AMD GPUs and MAKO on the other, and none between an NVIDIA and
  an AMD GPU, either way round; MAKO FG started on no GPU but the game's, and lsfg-vk has no GPU setting.
- No live lane runs MAKO on an HDR swapchain, so HDR quality's effect is not proven live. MAKO hands
  an HDR swapchain's colour space to a shader layer below it through a device function vkDaedalus
  does not export; which colour space the effects see in an HDR game with the effects before MAKO is
  an open question.

## What changes only at the next start

Everything else in the overlay applies while the game runs: effects on and off, adding, removing and
reordering effects, parameters, profiles, Safe Anti-Cheat, moving a row to a GPU the profile listed at
start, keys and the overlay's own settings. Frame generation's key and its On switch, the multiplier,
flow scale, performance mode, colour space and transfer function also apply live: lsfg-vk reloads its
file and the game rebuilds its swapchain. MAKO's Live, Pacing and Output groups, but for Gamescope VRR,
which no helper applies, and its Scaling method and sharpness apply live as MAKO reads its file; its
scaling factor and supersampling apply when the game rebuilds its swapchain.

The controls below are saved at once and marked Next launch until a start uses them.

| Control | Why it waits | Live alternative | Proven by |
| --- | --- | --- | --- |
| Effects before or after frame generation | The Vulkan loader fixes the order of the layers when the game creates its instance. vkdaedalus-run sets the order for the next start. | None | live lane ui: "Frame generation: effects after it waits for the next start", "vkdaedalus-run sets the order" |
| A profile switch, rename or new list of games for frame generation | lsfg-vk takes its profile when the game starts and finds it again by name on a reload. | None | live lane ui: "frame generation follows the profile" |
| Force vsync (FIFO), Keep swapchain image count | lsfg-vk reads them when it builds its swapchain, and its reload copies only the multiplier, flow scale, performance mode, colour space and transfer function (lsfg-vk-layer/src/hooks.cpp, Layer::update). | None | live lane ui: "Frame generation: Force vsync (FIFO) waits for the next start" and the same for Keep swapchain image count |
| Half precision, lsfg-vk.dll | lsfg-vk reads them once, when it starts its own Vulkan instance. | None | live lane ui: "Frame generation: Half precision waits for the next start", "Frame generation: Half precision applies at the next start" |
| MAKO's Ready at start, model, Ultra performance, Scaling on, Keep swapchain image count, Mailbox compatibility, GPU, half precision and `Lossless.dll` | MAKO reads them when the game starts and keeps them for the process; its status file marks a change to one as waiting for a process restart. | None | live lane ui: "the layer choice waits for the next start", "MAKO: Ready at start waits for the next start", "MAKO: Mailbox compatibility waits for the next start", "MAKO: a GPU named in the run waits for the next start", "MAKO: Half precision waits for the next start", "MAKO: Lossless.dll waits for the next start", "Scaling: On waits for the next start" |
| The frame generation layer of a profile | `vkdaedalus-run` loads the profile's layer alone when the game starts, and the loader fixes the layers then. | None | live lane ui: "frame generation, the layer switched in the run"; check run-loads-only-the-profiles-layer |
| Frame generation in a game started without lsfg-vk | A layer cannot join an instance that already exists. When lsfg-vk is installed and its DLL is found, vkdaedalus-run adds a 1x profile, so lsfg-vk loads in every game it starts. | Start the game through vkdaedalus-run | live lane ui: "vkdaedalus-run readies lsfg-vk" |
| Depth capture | The layer chooses its image hooks when the game asks for its device functions. | None | live lane ui: "Settings: Depth capture waits for the next start", "Settings: depth capture runs from the next start" |
| A GPU listed after the game's device was made | The four sharing extensions have to be on the game's device when it is created. | List the GPU in the profile before the game starts | live lane offload: "a GPU listed mid-game is used from the next start"; meson test gpu-assignment |
| vkDaedalus off for a game (profile none) | A layer cannot unload itself, so in the run where none is picked its present hook and key poll stay; the game's swapchain goes back to its own images when the game rebuilds it. | The overlay key brings vkDaedalus back in that run | live lane ui: "Effects: none in this run", "per-frame cost of none in this run" |

### Measured live

The live lane framegen runs vkcube under the real lsfg-vk with three effects. With one counter above
lsfg-vk and one below it, the key turns frame generation off and on, then lsfg-vk's file goes to 3x
and back to 1x. Each step must show 2, 1, 2, 3 and 1 frames for every frame the game draws, within
15 percent, with the effects before and after frame generation.

### What could become live

These need a decision before anyone builds them.

| Change | What it costs |
| --- | --- |
| Track depth images always, read them only while depth capture is on | Every image the game creates passes through the layer. |
| Turn on the sharing extensions whenever the machine has a second GPU that can share | They are on every game's device on a multi-GPU machine. |
| lsfg-vk copies Force vsync and Keep swapchain image count on a reload | A change in lsfg-vk, not here: two fields in Layer::update. |
| Load the layer at both places around lsfg-vk, one of them active | Not proven to work with the loader. |
