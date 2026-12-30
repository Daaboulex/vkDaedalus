#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C

if [ "$#" -ne 7 ]; then
    echo "usage: effects-without-a-card.sh <amd, intel or nvidia> <Mesa's drm-shims> <the folder of Mesa's driver manifests> <the layer> <the live helpers> <the live fixtures> <the validation layers>" >&2
    exit 2
fi
maker=$1 shims=$2 drivers=$3 layer=$4 helpers=$5 fixtures=$6 validation=$7
. "$(dirname "$0")/stand-in-cards.sh"

frames=30
effects=(cas smaa lut macro_spacing cube_lut compute_smoke texture_smoke uniform_smoke compute_writes_passed)
work=$PWD

for file in "$layer/share/vulkan/implicit_layer.d/vkdaedalus.json" "$helpers/bin/headless-probe" "$shim" "$manifest" \
    "$validation/share/vulkan/explicit_layer.d"; do
    [ -e "$file" ] || { echo "$file does not exist, so nothing runs on $maker_name" >&2; exit 1; }
done

refuse() {
    local card=$1 why=$2
    echo "$maker_name as $card, without a card: $why" >&2
    sed 's/^/    /' "$work/$card.log" >&2
    exit 1
}

for card in "${cards[@]}"; do
    home=$work/$card
    fx=$home-fx
    mkdir -p "$home/.config/vkdaedalus/reshade/Textures" "$fx" "$home-no-system-layers"
    cp "$fixtures/language/macro_spacing.fx" "$fixtures/lut/cube_lut.fx" "$fixtures/effects/compute_smoke.fx" \
        "$fixtures/effects/compute_writes_passed.fx" "$fixtures/effects/uniform_smoke.fx" "$fixtures/textures/texture_smoke.fx" "$fx/"
    cp "$fixtures/lut/identity.cube" "$fixtures/textures/solid.png" "$fixtures/textures/solid.dds" "$home/.config/vkdaedalus/reshade/Textures/"
    {
        (IFS=:; echo "effects = ${effects[*]}")
        for effect in macro_spacing cube_lut compute_smoke texture_smoke uniform_smoke compute_writes_passed; do echo "$effect = $fx/$effect.fx"; done
        echo "reshadeIncludePath = $fx"
        echo "enableOnLaunch = True"
        echo "lutFile = $home/.config/vkdaedalus/reshade/Textures/identity.cube"
    } >"$home/.config/vkdaedalus/vkdaedalus.conf"

    status=0
    env -i HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" XDG_DATA_HOME="$home/.local/share" \
        XDG_CONFIG_DIRS="$home-no-system-layers" XDG_DATA_DIRS="$layer/share" \
        "$chosen_by=$card" LD_PRELOAD="$shim" VK_DRIVER_FILES="$manifest" \
        VK_ADD_LAYER_PATH="$validation/share/vulkan/explicit_layer.d" VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation \
        VK_KHRONOS_VALIDATION_DEBUG_ACTION=VK_DBG_LAYER_ACTION_LOG_MSG VK_KHRONOS_VALIDATION_REPORT_FLAGS=error,warn,info \
        VK_KHRONOS_VALIDATION_VALIDATE_SYNC=true VK_KHRONOS_VALIDATION_SYNCVAL_SHADER_ACCESSES_HEURISTIC=true \
        VK_LOADER_DEBUG=layer ENABLE_VKDAEDALUS=1 VKDAEDALUS_LOG_LEVEL=debug VKDAEDALUS_LAUNCH_NOTICE=never \
        "$helpers/bin/headless-probe" "$frames" >"$work/$card.log" 2>&1 || status=$?

    [ "$status" -eq 0 ] || refuse "$card" "the test program ended with $status"
    is_the_card "$card" "$work/$card.log" \
        || refuse "$card" "the test program got another GPU: $(sed -n 's/^headless-probe: GPU //p' "$work/$card.log")"
    for index in "${!effects[@]}"; do
        grep -qx "vkDaedalus debug: creating effect $index: ${effects[$index]}" "$work/$card.log" \
            || refuse "$card" "the layer did not build ${effects[$index]} as effect $index"
    done
    built=${#effects[@]} left_out=
    if ! reads_images_without_a_format "$card"; then
        built=$((built - 1)) left_out=", compute_smoke left out for the one feature this GPU lacks"
        grep -q '^vkDaedalus warn: *compute_smoke is left out on this GPU: .*(shaderStorageImageReadWithoutFormat)$' "$work/$card.log" \
            || refuse "$card" "the layer did not say that compute_smoke needs a feature this GPU lacks"
    fi
    complaints=$(grep -E '^vkDaedalus (err|warn):' "$work/$card.log" || true)
    if [ -n "$left_out" ]; then complaints=$(sed '/^vkDaedalus warn: *compute_smoke is left out on this GPU: /d' <<<"$complaints"); fi
    [ -z "$complaints" ] || refuse "$card" "the layer logged an error or a warning: $complaints"
    grep -q "^Validation Information: \\[ CURRENT-VALIDATION-ENABLED \\]" "$work/$card.log" \
        || refuse "$card" "the validation layer never reported itself active"
    under=$(awk -v v="\"VK_LAYER_KHRONOS_validation\"" -v b="\"VK_LAYER_VKDAEDALUS_post_processing\"" '
        /Insert instance layer/ { if (index($0, v) && !vi) vi = NR; if (index($0, b) && !bi) bi = NR }
        END { print (vi && bi && vi < bi) ? "yes" : "no" }' "$work/$card.log")
    [ "$under" = yes ] || refuse "$card" "the validation layer is not under vkDaedalus in the loader's chain"
    if grep -q -E '^Validation (Error|Warning):' "$work/$card.log"; then
        refuse "$card" "the validation layer objected to a call"
    fi
    grep -q '^vkDaedalus debug: present cycle ' "$work/$card.log" \
        || refuse "$card" "the layer presented no frame"
    grep -qx "headless-probe: presented $frames frames" "$work/$card.log" \
        || refuse "$card" "the test program did not present its $frames frames"
    echo "$maker_name as $card, without a card: $built effects built$left_out, $frames frames presented, validation silent"
done
