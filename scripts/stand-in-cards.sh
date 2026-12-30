case "$maker" in
    amd)
        maker_name="AMD's driver" shim=$shims/lib/libamdgpu_noop_drm_shim.so manifest=$drivers/radeon_icd chosen_by=AMDGPU_GPU_ID
        cards=(polaris10 vega10 navi10 navi21 vangogh navi31 gfx1201) corpus_cards=(polaris10 gfx1201)
        ;;
    intel)
        maker_name="Intel's driver" shim=$shims/lib/libintel_noop_drm_shim.so manifest=$drivers/intel_icd chosen_by=INTEL_STUB_GPU_PLATFORM
        cards=(skl tgl adl dg2 bmg) corpus_cards=(skl bmg)
        ;;
    nvidia)
        maker_name="NVIDIA's open driver" shim=$shims/lib/libnouveau_noop_drm_shim.so manifest=$drivers/nouveau_icd chosen_by=NOUVEAU_CHIPSET
        cards=(164 172 192 1b2) corpus_cards=(164 1b2)
        ;;
    *)
        echo "$0: $maker is no maker with a stand-in card: amd, intel or nvidia" >&2
        exit 2
        ;;
esac
manifest=$(echo "$manifest".*.json)

is_the_card() {
    local card=$1 log=$2
    case "$maker" in
        amd) grep -q "^headless-probe: GPU .*(RADV ${card^^})\$" "$log" ;;
        intel) grep -q "^headless-probe: GPU Intel(R) .*(${card^^}[ )-]" "$log" ;;
        nvidia) grep -q '^headless-probe: GPU NVK' "$log" && grep -q "^headless-probe: device ${card:1:2}0${card:0:1}de10" "$log" ;;
    esac
}

reads_images_without_a_format() {
    case "$maker $1" in
        'intel skl' | 'intel tgl' | 'intel adl') return 1 ;;
        *) return 0 ;;
    esac
}
