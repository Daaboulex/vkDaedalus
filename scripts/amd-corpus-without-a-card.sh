#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C

if [ "$#" -lt 6 ]; then
    echo "usage: amd-corpus-without-a-card.sh <the layer> <the live helpers> <Mesa's amdgpu drm-shim library> <RADV's manifest> <a software driver's manifest> <shader pack directory>..." >&2
    exit 2
fi
layer=$1 helpers=$2 shim=$3 radv=$4 software=$5
shift 5

frames=3
batch_size=10
families=(polaris10 gfx1201)
work=$PWD

for file in "$layer/share/vulkan/implicit_layer.d/vkdaedalus.json" "$helpers/bin/headless-probe" "$shim" "$radv" "$software"; do
    [ -e "$file" ] || { echo "$file does not exist, so no shader runs on AMD's driver" >&2; exit 1; }
done

run_layer() {
    local home=$1 driver=$2 family=$3 log=$4
    local card=()
    if [ -n "$family" ]; then card=(AMDGPU_GPU_ID="$family" LD_PRELOAD="$shim"); fi
    env -i HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" XDG_DATA_HOME="$home/.local/share" \
        XDG_CONFIG_DIRS="$work/no-system-layers" XDG_DATA_DIRS="$layer/share" "${card[@]}" VK_DRIVER_FILES="$driver" \
        ENABLE_VKDAEDALUS=1 VKDAEDALUS_LOG_LEVEL=debug VKDAEDALUS_LAUNCH_NOTICE=never \
        "$helpers/bin/headless-probe" "$frames" >"$log" 2>&1
}

home_for() {
    local home=$1 effects=$2
    mkdir -p "$home/.config/vkdaedalus/configs"
    printf 'effects = "%s"\nenableOnLaunch = True\n' "$effects" >"$home/.config/vkdaedalus/vkdaedalus.conf"
    printf 'safeAntiCheat = false\n' >"$home/.config/vkdaedalus/configs/headless-probe.conf"
}

mkdir -p "$work/no-system-layers" "$work/scan/.config/vkdaedalus/reshade"
number=0
for pack in "$@"; do
    number=$((number + 1))
    cp -r "$pack" "$work/scan/.config/vkdaedalus/reshade/$(printf '%03d' "$number")"
done
chmod -R u+w "$work/scan"

packs=$work/scan/.config/vkdaedalus/reshade
find "$packs" -type f -name '*.fx' -printf '%f\n' | sed 's/\.fx$//' | sort -u >"$work/names.txt"
[ -s "$work/names.txt" ] || { echo "no .fx file in the $# pack(s) given, so nothing runs on AMD's driver" >&2; exit 1; }
split -l "$batch_size" -d -a 3 "$work/names.txt" "$work/batch-"

home_for "$work/scan" "$(sed -n 1p "$work/names.txt")"
if ! run_layer "$work/scan" "$software" "" "$work/scan.log"; then
    sed 's/^/    /' "$work/scan.log" >&2
    echo "the run that lets the layer find the packs' shader folders failed" >&2
    exit 1
fi
folders=$work/scan/.config/vkdaedalus/shader_manager.conf
if [ ! -f "$folders" ] || ! grep -q '^shaderPath = ' "$folders"; then
    echo "the layer found no shader folder in the $# pack(s), so no shader of them would run" >&2
    exit 1
fi

{
    grep -v '^shaderPath = ' "$folders"
    {
        grep '^shaderPath = ' "$folders"
        find "$packs" -type f -name '*.fx' -printf 'shaderPath = %h\n'
    } | sort -u
} >"$work/folders.conf"

run_batch() {
    local tag=$1 driver=$2 family=$3 gpu=$4 batch=$5 name home log status=0
    name=$(basename "$batch")
    home=$work/$tag/$name
    log=$work/$tag-$name.log
    home_for "$home" "$(paste -sd: "$batch")"
    cp "$work/folders.conf" "$home/.config/vkdaedalus/shader_manager.conf"
    run_layer "$home" "$driver" "$family" "$log" || status=$?
    if [ "$status" -ne 0 ]; then
        {
            sed 's/^/    /' "$log"
            echo "$tag: the test program ended with $status on the shaders $(paste -sd' ' "$batch")"
        } >"$work/$tag-$name.failed"
        return
    fi
    if ! grep -q "^headless-probe: GPU .*$gpu" "$log"; then
        echo "$tag: the GPU the test program got is not $gpu: $(grep -m1 '^headless-probe: GPU' "$log")" >"$work/$tag-$name.failed"
        return
    fi
    {
        grep -E '^vkDaedalus (err|warn):' "$log" || true
        sed -n 's/^vkDaedalus info:  left out of the chain, as they failed or were refused: //p' "$log" \
            | tr ',' '\n' | sed -n 's/^ *\(.\+\)$/left out: \1/p'
        sed -n -E 's/^vkDaedalus debug: creating effect [0-9]+: (.*)$/built: \1/p' "$log"
    } | sed "s|$home/|<home>/|g" >"$work/$tag-$name.unfinished"
    mv "$work/$tag-$name.unfinished" "$work/$tag-$name.outcome"
}

workers=${NIX_BUILD_CORES:-0}
[ "$workers" -gt 0 ] || workers=$(nproc)
start_batch() {
    while [ "$(jobs -rp | wc -l)" -ge "$workers" ]; do wait -n || true; done
    run_batch "$@" &
}
for batch in "$work"/batch-???; do
    start_batch software "$software" "" llvmpipe "$batch"
    for family in "${families[@]}"; do
        start_batch "$family" "$radv" "$family" "(RADV ${family^^})" "$batch"
    done
done
wait

for tag in software "${families[@]}"; do
    for batch in "$work"/batch-???; do
        name=$(basename "$batch")
        if [ -e "$work/$tag-$name.failed" ]; then
            cat "$work/$tag-$name.failed" >&2
            exit 1
        fi
        [ -e "$work/$tag-$name.outcome" ] || { echo "$tag: the run of the shaders $(paste -sd' ' "$batch") left no outcome" >&2; exit 1; }
    done
    sort -u "$work/$tag"-batch-???.outcome >"$work/outcome-$tag.txt"
done

never_loaded=$(sed -n -E 's/^vkDaedalus warn:  (.*) stays out of the chain until its effects reload: no file is saved for it.*/\1/p' "$work/outcome-software.txt")
if [ -n "$never_loaded" ]; then
    echo "    ${never_loaded//$'\n'/$'\n'    }" >&2
    echo "the layer found no file for the shaders above, so they never ran on any driver" >&2
    exit 1
fi

built_on_software=$(grep -c '^built: ' "$work/outcome-software.txt" || true)
[ "$built_on_software" -gt 0 ] || { echo "the software driver built no shader of the corpus, so there is nothing to compare AMD's driver with" >&2; exit 1; }

for family in "${families[@]}"; do
    only=$(comm -13 "$work/outcome-software.txt" "$work/outcome-$family.txt")
    if [ -n "$only" ]; then
        echo "    ${only//$'\n'/$'\n'    }" >&2
        echo "AMD's driver as $family, without a card: the lines above come up there and not on the software driver" >&2
        exit 1
    fi
    missing=$(comm -23 <(grep '^built: ' "$work/outcome-software.txt") <(grep '^built: ' "$work/outcome-$family.txt" || true))
    if [ -n "$missing" ]; then
        echo "    ${missing//$'\n'/$'\n'    }" >&2
        echo "AMD's driver as $family, without a card: the shaders above are built on the software driver and not there" >&2
        exit 1
    fi
    echo "AMD's driver as $family, without a card: $(grep -c '^built: ' "$work/outcome-$family.txt") shaders of the corpus built, none refused or failed that the software driver builds"
done
