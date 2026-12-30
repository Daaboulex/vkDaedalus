#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C

if [ "$#" -ne 6 ]; then
    echo "usage: amd-without-a-card.sh <the layer> <the live helpers> <the live fixtures> <Mesa's amdgpu drm-shim library> <RADV's manifest> <the validation layers>" >&2
    exit 2
fi
layer=$1 helpers=$2 fixtures=$3 shim=$4 driver=$5 validation=$6

frames=30
effects=(cas smaa lut macro_spacing cube_lut compute_smoke texture_smoke uniform_smoke)
families=(polaris10 vega10 navi10 navi21 vangogh navi31 gfx1201)
work=$PWD

for file in "$layer/share/vulkan/implicit_layer.d/vkdaedalus.json" "$helpers/bin/headless-probe" "$shim" "$driver" \
    "$validation/share/vulkan/explicit_layer.d"; do
    [ -e "$file" ] || { echo "$file does not exist, so nothing runs on AMD's driver" >&2; exit 1; }
done

refuse() {
    local family=$1 why=$2
    echo "AMD's driver as $family, without a card: $why" >&2
    sed 's/^/    /' "$work/$family.log" >&2
    exit 1
}

for family in "${families[@]}"; do
    home=$work/$family
    fx=$home-fx
    mkdir -p "$home/.config/vkdaedalus/reshade/Textures" "$fx" "$home-no-system-layers"
    cp "$fixtures/language/macro_spacing.fx" "$fixtures/lut/cube_lut.fx" "$fixtures/effects/compute_smoke.fx" \
        "$fixtures/effects/uniform_smoke.fx" "$fixtures/textures/texture_smoke.fx" "$fx/"
    cp "$fixtures/lut/identity.cube" "$fixtures/textures/solid.png" "$fixtures/textures/solid.dds" "$home/.config/vkdaedalus/reshade/Textures/"
    {
        (IFS=:; echo "effects = ${effects[*]}")
        for effect in macro_spacing cube_lut compute_smoke texture_smoke uniform_smoke; do echo "$effect = $fx/$effect.fx"; done
        echo "reshadeIncludePath = $fx"
        echo "enableOnLaunch = True"
        echo "lutFile = $home/.config/vkdaedalus/reshade/Textures/identity.cube"
    } >"$home/.config/vkdaedalus/vkdaedalus.conf"

    status=0
    env -i HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" XDG_DATA_HOME="$home/.local/share" \
        XDG_CONFIG_DIRS="$home-no-system-layers" XDG_DATA_DIRS="$layer/share" \
        AMDGPU_GPU_ID="$family" LD_PRELOAD="$shim" VK_DRIVER_FILES="$driver" \
        VK_ADD_LAYER_PATH="$validation/share/vulkan/explicit_layer.d" VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation \
        VK_KHRONOS_VALIDATION_DEBUG_ACTION=VK_DBG_LAYER_ACTION_LOG_MSG VK_KHRONOS_VALIDATION_REPORT_FLAGS=error,warn,info \
        VK_KHRONOS_VALIDATION_VALIDATE_SYNC=true VK_KHRONOS_VALIDATION_SYNCVAL_SHADER_ACCESSES_HEURISTIC=true \
        VK_LOADER_DEBUG=layer ENABLE_VKDAEDALUS=1 VKDAEDALUS_LOG_LEVEL=debug VKDAEDALUS_LAUNCH_NOTICE=never \
        "$helpers/bin/headless-probe" "$frames" >"$work/$family.log" 2>&1 || status=$?

    [ "$status" -eq 0 ] || refuse "$family" "the test program ended with $status"
    grep -q "^headless-probe: GPU .*(RADV ${family^^})\$" "$work/$family.log" \
        || refuse "$family" "the GPU the test program got is not RADV's ${family^^}, so AMD's driver was not what ran"
    for index in "${!effects[@]}"; do
        grep -qx "vkDaedalus debug: creating effect $index: ${effects[$index]}" "$work/$family.log" \
            || refuse "$family" "the layer did not build ${effects[$index]} as effect $index"
    done
    if grep -q -E '^vkDaedalus (err|warn):' "$work/$family.log"; then
        refuse "$family" "the layer logged an error or a warning"
    fi
    grep -q "^Validation Information: \\[ CURRENT-VALIDATION-ENABLED \\]" "$work/$family.log" \
        || refuse "$family" "the validation layer never reported itself active"
    under=$(awk -v v="\"VK_LAYER_KHRONOS_validation\"" -v b="\"VK_LAYER_VKDAEDALUS_post_processing\"" '
        /Insert instance layer/ { if (index($0, v) && !vi) vi = NR; if (index($0, b) && !bi) bi = NR }
        END { print (vi && bi && vi < bi) ? "yes" : "no" }' "$work/$family.log")
    [ "$under" = yes ] || refuse "$family" "the validation layer is not under vkDaedalus in the loader's chain"
    if grep -q -E '^Validation (Error|Warning):' "$work/$family.log"; then
        refuse "$family" "the validation layer objected to a call"
    fi
    grep -q '^vkDaedalus debug: present cycle ' "$work/$family.log" \
        || refuse "$family" "the layer presented no frame"
    grep -qx "headless-probe: presented $frames frames" "$work/$family.log" \
        || refuse "$family" "the test program did not present its $frames frames"
    echo "AMD's driver as $family, without a card: ${#effects[@]} effects built, $frames frames presented, validation silent"
done
