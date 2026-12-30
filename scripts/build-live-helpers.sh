set -euo pipefail
if [ "$#" -ne 2 ]; then
    echo "usage: build-live-helpers.sh <the repository's test folder> <output prefix>" >&2
    exit 2
fi
test=$1 out=$2
cc=${CC:-cc}
mkdir -p "$out/bin" "$out/lib" "$out/share/vulkan/implicit_layer.d" "$out/share/vulkan/explicit_layer.d"

"$cc" -O2 -o "$out/bin/queue-wait-bench" "$test/queue-wait/queue_wait_bench.c" -lvulkan
"$cc" -O2 -Wall -Werror -o "$out/bin/api-probe" "$test/api-probe/api_probe.c" -lvulkan
"$cc" -O2 -Wall -Werror -pthread -o "$out/bin/queue-race-probe" "$test/queue-race-probe/queue_race_probe.c" -lvulkan -lxcb
"$cc" -O2 -Wall -Werror -o "$out/bin/two-swapchain-probe" "$test/two-swapchain-probe/two_swapchain_probe.c" -lvulkan -lxcb
"$cc" -O2 -Wall -Werror -o "$out/bin/x11-input-probe" "$test/x11-input-probe/x11_input_probe.c" -lvulkan -lX11 -lXi
"$cc" -O2 -Wall -Werror -pthread -o "$out/bin/exit-probe" "$test/exit-probe/exit_probe.c" -lvulkan -lX11
"$cc" -O2 -Wall -Werror -o "$out/bin/swapchain-probe" "$test/swapchain-probe/swapchain_probe.c" -lvulkan -lxcb
"$cc" -O2 -Wall -Werror -o "$out/bin/headless-probe" "$test/headless-probe/headless_probe.c" -lvulkan
"$cc" -O2 -Wall -Werror -o "$out/bin/pixel-probe" "$test/pixel-probe/pixel_probe.c"
"$cc" -O2 -Wall -Werror -o "$out/bin/grab-probe" "$test/focus-loss/grab_probe.c" -lX11
"$cc" -O2 -Wall -Werror -o "$out/bin/close-window" "$test/close-window/close_window.c" -lX11
"$cc" -O2 -Wall -Werror -o "$out/bin/multi-gpu-probe" "$test/multi-gpu-probe/multi_gpu_probe.c" -lvulkan
"$cc" -O2 -Wall -Werror -o "$out/bin/gpu-choice-probe" "$test/gpu-choice-probe/gpu_choice_probe.c" -lvulkan -lxcb
"$cc" -O2 -Wall -Werror -o "$out/bin/frame-values" "$test/frame-dump/frame_values.c"
install -m 755 "$test/held-input/held-input-verdict.sh" "$out/bin/held-input-verdict"

if command -v wayland-scanner >/dev/null && pkg-config --exists wayland-client wayland-protocols xkbcommon; then
    protocols=$(pkg-config --variable=pkgdatadir wayland-protocols)
    gen=$(mktemp -d)
    for xml in "$protocols/stable/xdg-shell/xdg-shell.xml" "$protocols/unstable/pointer-constraints/pointer-constraints-unstable-v1.xml" \
        "$protocols/unstable/relative-pointer/relative-pointer-unstable-v1.xml" "$test"/wayland-input/*.xml; do
        name=$(basename "$xml" .xml)
        wayland-scanner client-header "$xml" "$gen/$name-client-protocol.h"
        wayland-scanner private-code "$xml" "$gen/$name-protocol.c"
    done
    read -r -a wayland_flags <<<"$(pkg-config --cflags --libs wayland-client xkbcommon)"
    "$cc" -O2 -Wall -Werror -I"$gen" -o "$out/bin/wayland-input-probe" "$test/wayland-input/wayland_input_probe.c" "$gen/xdg-shell-protocol.c" \
        "$gen/pointer-constraints-unstable-v1-protocol.c" "$gen/relative-pointer-unstable-v1-protocol.c" "${wayland_flags[@]}" -lvulkan
    "$cc" -O2 -Wall -Werror -I"$gen" -o "$out/bin/colour-probe" "$test/colour-probe/colour_probe.c" "$gen/xdg-shell-protocol.c" \
        "${wayland_flags[@]}" -lvulkan -lxcb -lm
    "$cc" -O2 -Wall -Werror -I"$gen" -o "$out/bin/wayland-inject" "$test/wayland-input/wayland_inject.c" "$gen/fake-input-protocol.c" \
        "$gen/virtual-keyboard-unstable-v1-protocol.c" "$gen/wlr-virtual-pointer-unstable-v1-protocol.c" "${wayland_flags[@]}"
    rm -rf "${gen:?}"
else
    echo "build-live-helpers: without wayland-scanner and the wayland-client, wayland-protocols and xkbcommon development files the Wayland input helpers are left out" >&2
fi

"$cc" -shared -fPIC -O2 -Wall -Werror -o "$out/lib/libvkdaedalus-test-absent.so" "$test/preload/absent.c"
"$cc" -shared -fPIC -O2 -Wall -Werror -o "$out/lib/libvkdaedalus-test-needs-absent.so" "$test/preload/needs_absent.c" \
    -L"$out/lib" -Wl,--no-as-needed -lvkdaedalus-test-absent
rm "$out/lib/libvkdaedalus-test-absent.so"
"$cc" -shared -fPIC -O2 -Wall -Werror -o "$out/lib/libvkdaedalus-test-overlay-interposer.so" "$test/preload/overlay_interposer.c" -ldl -lX11
"$cc" -shared -fPIC -O2 -Wall -Werror -o "$out/lib/libvkdaedalus-test-dlsym-table.so" "$test/preload/dlsym_table.c" -ldl -Wl,--no-as-needed -lX11

test_layer() {
    local library=$1 folder=$2 manifests=$3 name=$4 description=$5 extra=$6
    "$cc" -shared -fPIC -O2 -Wall -Werror -o "$out/lib/lib$library.so" "$test/$folder/$library.c" -ldl -lm
    printf '{"file_format_version": "1.1.0", "layer": {"name": "%s", "type": "GLOBAL", "library_path": "%s", "api_version": "1.3.0", "implementation_version": "1", "description": "%s"%s}}\n' \
        "$name" "$out/lib/lib$library.so" "$description" "$extra" >"$out/share/vulkan/$manifests/$library.json"
}
test_layer mock_framegen mock-framegen implicit_layer.d VK_LAYER_MOCK_framegen "structural mock of a frame-generation layer" \
    ', "disable_environment": {"DISABLE_MOCK_FRAMEGEN": "1"}'
test_layer fault_inject fault-inject explicit_layer.d VK_LAYER_VKBASALT_TEST_fault_inject \
    "fails one named Vulkan call when the named library makes it" ''
test_layer frame_dump frame-dump explicit_layer.d VK_LAYER_VKBASALT_TEST_frame_dump \
    "writes one presented frame, as its stored channel values, to a file" ''
