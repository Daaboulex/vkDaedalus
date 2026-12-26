#include "mako_status.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace vkBasalt;
namespace fs = std::filesystem;

static int failures = 0;

static void expect(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what.c_str());
    failures++;
}

static std::string profileText(const std::string& model, bool scaling)
{
    return std::string("{\"name\":\"vkdaedalus \\\"default\\\"\",\"gpu\":null,\"multiplier\":2,\"gamescope_vrr_mode\":\"follow-steam\",")
           + "\"frame_generation_provisioned\":true,\"frame_generation_model\":\"" + model + "\",\"frame_generation_enabled\":false,\"scaling_enabled\":"
           + (scaling ? "true" : "false") + ",\"scaling_method\":\"mako\",\"scaling_factor\":1.5,\"scaling_sharpness\":0.800000012,\"pacing\":\"none\"}";
}

static std::string statusText(const std::string& role, int context, const std::string& appliedModel, bool appliedScaling, bool active, const std::string& reason,
                              const std::string& sizes, const std::string& method)
{
    return "{\"schema_version\":5,\"pid\":4242,\"process_start_ticks\":77,\"context\":" + std::to_string(context) + ",\"role\":\"" + role
           + "\",\"updated_unix_ms\":1794503850123,\"state_revision\":3,\"phase\":\"active\",\"reason\":\"configuration\",\"pending\":{\"frame_generation_private\":false,"
             "\"spatial_private\":false,\"swapchain_recreation\":false,\"process_restart\":false},\"applied_generated_capacity\":0,\"frame_generation_active\":false,"
             "\"frame_generation_unavailable\":{\"reason\":\"offscreen-x11-window\"},\"gpu_headroom_state\":\"off\",\"spatial_scaling\":{\"active\":"
           + (active ? "true" : "false") + ",\"activation_supported\":true,\"inactive_reason\":" + (reason.empty() ? "null" : "\"" + reason + "\"")
           + ",\"constraint_reason\":null," + sizes + ",\"gamescope_target_width\":0,\"gamescope_target_height\":0,\"requested_method\":\"mako\",\"active_method\":\""
           + method + "\",\"effective_factor\":1.5,\"pipeline\":\"pre-frame-generation\",\"supersampling_active\":false,\"fallback_reason\":null,"
             "\"non_supersampling_factor_ceiling\":null},\"requested\":"
           + profileText("lossless-scaling", true) + ",\"applied\":" + profileText(appliedModel, appliedScaling) + ",\"error\":null}\n";
}

static std::string sizesText(int sourceWidth, int sourceHeight, int presentationWidth, int presentationHeight)
{
    return "\"source_width\":" + std::to_string(sourceWidth) + ",\"source_height\":" + std::to_string(sourceHeight) + ",\"presentation_width\":"
           + std::to_string(presentationWidth) + ",\"presentation_height\":" + std::to_string(presentationHeight);
}

static std::string swapped(std::string text, const std::string& from, const std::string& to)
{
    const size_t at = text.find(from);
    return at == std::string::npos ? std::string() : text.replace(at, from.size(), to);
}

static void write(const fs::path& path, const std::string& text)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("usage: mako-status-test <work folder>\n");
        return 2;
    }
    const fs::path work = argv[1];
    fs::remove_all(work);
    fs::create_directories(work / "runtime-state");

    const std::string scalingText = statusText("frame-generation", 1, "mako-fg", true, true, "", sizesText(853, 480, 1280, 720), "mako");
    std::string       problem;
    const std::optional<MakoStatus> scaling = parseMakoStatus(scalingText, problem);
    expect(scaling && problem.empty(), "a status file as MAKO writes it is read: " + problem);
    if (scaling)
    {
        expect(scaling->role == "frame-generation" && scaling->context == 1, "its role and its swapchain's context are read");
        expect(scaling->appliedModel == "mako-fg" && scaling->appliedScalingEnabled, "the model and the Scaling switch are read from the applied profile, not the requested one");
        expect(scaling->scalingActive && !scaling->scalingInactiveReason && scaling->scalingMethod == "mako", "active scaling has no inactive reason and names its method");
        expect(scaling->sourceWidth == 853 && scaling->sourceHeight == 480 && scaling->presentationWidth == 1280 && scaling->presentationHeight == 720,
               "the source and presentation sizes are read");
        expect(makoScalingSizes(*scaling) == "853x480 to 1280x720", "the sizes are shown as source to presentation");
        expect(!scaling->generationActive && scaling->generationUnavailableReason == "offscreen-x11-window",
               "whether frame generation runs for the swapchain and MAKO's reason it cannot are read");
    }
    const std::string generatingText =
        swapped(swapped(scalingText, "\"frame_generation_active\":false", "\"frame_generation_active\":true"), "{\"reason\":\"offscreen-x11-window\"}", "null");
    const std::optional<MakoStatus> generating = parseMakoStatus(generatingText, problem);
    expect(generating && generating->generationActive && !generating->generationUnavailableReason,
           "frame generation reported active, with null for its unavailable reason, is read as running with no reason");
    const std::optional<MakoStatus> matched = parseMakoStatus(swapped(generatingText, "\"applied\":{", "\"applied\":{\"target_fps\":144,"), problem);
    expect(matched && matched->appliedTargetFps == 144u,
           "the target MAKO applies, which it matches to gamescope's refresh when Display refresh is on, is read from the applied profile");
    expect(generating && !generating->appliedTargetFps, "a status naming no applied target leaves it unknown rather than zero");
    const std::string appliedHead   = "\"applied\":{\"name\":\"vkdaedalus \\\"default\\\"\",\"gpu\":null";
    const std::string requestedHead = "\"requested\":{\"name\":\"vkdaedalus \\\"default\\\"\",\"gpu\":null";
    const std::string elsewhereText = swapped(swapped(scalingText, appliedHead, "\"applied\":{\"name\":\"vkdaedalus \\\"default\\\"\",\"gpu\":\"0xABCD:0x2684\""),
                                              "\"error\":null", "\"error\":\"failed to create swapchain context\"");
    const std::optional<MakoStatus> elsewhere = parseMakoStatus(elsewhereText, problem);
    expect(scaling && !scaling->appliedGpu && !scaling->error, "a status whose applied GPU and error are null names no GPU and no error");
    expect(elsewhere && elsewhere->appliedGpu == "0xABCD:0x2684" && elsewhere->error == "failed to create swapchain context",
           "the GPU MAKO's applied profile names and MAKO's error are read as MAKO wrote them");
    const std::optional<MakoStatus> requestedOnly =
        parseMakoStatus(swapped(scalingText, requestedHead, "\"requested\":{\"name\":\"vkdaedalus \\\"default\\\"\",\"gpu\":\"0xABCD:0x2684\""), problem);
    expect(requestedOnly && !requestedOnly->appliedGpu && requestedOnly->requestedGpu == "0xABCD:0x2684",
           "a GPU only requested, which MAKO reads at the next start, is not the one it applies");
    const std::string nativeText =
        statusText("frame-generation", 2, "lossless-scaling", true, false, "application-extent-mismatch", sizesText(1280, 720, 1280, 720), "native");
    const std::optional<MakoStatus> native = parseMakoStatus(nativeText, problem);
    expect(native && !native->scalingActive && native->scalingInactiveReason == "application-extent-mismatch", "inactive scaling carries MAKO's reason");

    for (const std::string& broken : {std::string(), std::string("[]"), std::string("{\"role\":\"frame-generation\""), scalingText + "x",
                                      statusText("frame-generation", 1, "mako-fg", true, true, "", "\"source_width\":853", "mako"),
                                      statusText("frame-generation", -1, "mako-fg", true, true, "", sizesText(853, 480, 1280, 720), "mako"),
                                      statusText("frame-generation", 1, "mako-fg", true, true, "", sizesText(853, 480, 1280, -720), "mako"),
                                      swapped(scalingText, "\"frame_generation_active\":false,", ""),
                                      swapped(scalingText, "\"frame_generation_unavailable\":{\"reason\":\"offscreen-x11-window\"}", "\"frame_generation_unavailable\":3"),
                                      swapped(scalingText, "{\"reason\":\"offscreen-x11-window\"}", "{\"reason\":3}"),
                                      swapped(scalingText, appliedHead, "\"applied\":{\"name\":\"vkdaedalus \\\"default\\\"\",\"gpu\":3"),
                                      swapped(scalingText, appliedHead, "\"applied\":{\"name\":\"vkdaedalus \\\"default\\\"\""),
                                      swapped(scalingText, "\"error\":null", "\"error\":3"), swapped(scalingText, ",\"error\":null", "")})
    {
        problem.clear();
        expect(!parseMakoStatus(broken, problem) && !problem.empty(), "a file that is no whole status is refused with a reason: " + broken.substr(0, 40));
    }
    std::string deep = "1";
    for (int i = 0; i < 64; i++)
        deep = "{\"a\":" + deep + "}";
    expect(!parseMakoStatus(deep, problem), "a file nested deeper than any status is refused");

    expect(makoStatusFolder("/home/a/.config/mako-render/conf.toml") == "/home/a/.config/mako-render/runtime-state" && makoStatusFolder("/named/mako.toml") == "/named/runtime-state",
           "MAKO's status folder is runtime-state beside its file");
    expect(isMakoStatusFileOf("4242-77-frame-generation-1.json", 4242, 77) && isMakoStatusFileOf("4242-77-spatial-scaling-3.json", 4242, 77),
           "a status file of this process is its own, for either of MAKO's roles");
    expect(!isMakoStatusFileOf("4242-78-frame-generation-1.json", 4242, 77) && !isMakoStatusFileOf("14242-77-frame-generation-1.json", 4242, 77)
               && !isMakoStatusFileOf("4242-77-frame-generation-1.json.lock", 4242, 77) && !isMakoStatusFileOf("4242-77-frame-generation-1.json.tmp", 4242, 77),
           "another process's file, a process id reused with another start time, a lock and a half-written file are not");

    if (scaling && native)
    {
        expect(makoStatusIsOfSwapchain(*scaling, 853, 480) && makoStatusIsOfSwapchain(*scaling, 1280, 720) && !makoStatusIsOfSwapchain(*scaling, 1920, 1080)
                   && !makoStatusIsOfSwapchain(*scaling, 853, 720),
               "a status is this swapchain's when the swapchain has its source size, above MAKO, or its presentation size, below MAKO");

        MakoStatus older       = *native;
        older.context          = 1;
        MakoStatus lowerRole   = *scaling;
        lowerRole.role         = "spatial-scaling";
        lowerRole.context      = 1;
        lowerRole.appliedModel = "lossless-scaling";
        MakoStatus upperRole   = *native;
        upperRole.context      = 9;
        upperRole.appliedModel = "mako-fg";
        upperRole.scalingInactiveReason.reset();
        expect(makoScalingStatus({}) == nullptr && makoGenerationStatus({}) == nullptr, "no status file gives no status");
        expect(makoScalingStatus({older, *native})->context == 2 && makoGenerationStatus({*native, older})->context == 2,
               "of two swapchains of the same size the newer one's status is taken");
        expect(makoScalingStatus({upperRole, lowerRole})->role == "spatial-scaling" && makoGenerationStatus({upperRole, lowerRole})->role == "frame-generation",
               "with MAKO split in two roles the scaling comes from the role that scales and the model from the one that generates");
        expect(makoScalingStatus({upperRole, older})->context == 1, "of two inactive ones the one that names a reason is taken");

        expect(makoFellBackToMakoFg("lossless-scaling", {*scaling}), "MAKO started for the Lossless Scaling model and running MAKO FG fell back");
        expect(!makoFellBackToMakoFg("lossless-scaling", {*native}) && !makoFellBackToMakoFg("mako-fg", {*scaling}) && !makoFellBackToMakoFg("lossless-scaling", {})
                   && !makoFellBackToMakoFg("lossless-scaling", {lowerRole}),
               "running the model it started for, started for MAKO FG, with no status, or with only the scaling role's status, it did not");

        if (generating)
        {
            MakoStatus inactive                 = *generating;
            inactive.generationActive           = false;
            MakoStatus unnamed                  = *scaling;
            unnamed.generationUnavailableReason = "a-reason-this-card-has-no-words-for";
            const MakoStatus scalerOnly         = lowerRole;
            expect(!makoGenerationPaused({}) && !makoGenerationPaused({*generating}),
                   "with no status file, or frame generation reported active, nothing is called paused");
            expect(makoGenerationPaused({inactive}) == "MAKO's status file says frame generation is not active for this swapchain",
                   "reported inactive with no reason, it says what MAKO wrote and claims no cause");
            expect(makoGenerationPaused({*scaling}) == "MAKO generates no frames: the game draws offscreen, where generated frames cannot reach the screen"
                       && makoGenerationPaused({unnamed}) == "MAKO generates no frames, and names the reason a-reason-this-card-has-no-words-for",
                   "reported unavailable, it gives MAKO's reason in words, or names one it has no words for as MAKO names it");
            expect(!makoGenerationPaused({scalerOnly, *generating}),
                   "with MAKO split in two roles the state comes from the role that generates, not the one that scales");
        }

        const MakoStatusRead none;
        const MakoStatusRead unreadable{{}, "MAKO's status file is not a JSON object"};
        const MakoStatusRead active{{*scaling}, ""};
        const MakoStatusRead inactive{{*native}, ""};
        MakoStatus           startedOff     = *native;
        startedOff.appliedScalingEnabled    = false;
        startedOff.scalingInactiveReason.reset();
        MakoStatus unexplained = *native;
        unexplained.scalingInactiveReason.reset();
        expect(makoScalingShown(false, false, active) == MakoScalingShown{MakoScalingRun::Off, "", ""}
                   && makoScalingShown(true, false, active) == MakoScalingShown{MakoScalingRun::NotStarted, "", ""},
               "while MAKO does not run the profile, Scaling is off or waits for the start, whatever a status file says");
        expect(makoScalingShown(true, true, active) == MakoScalingShown{MakoScalingRun::Scaling, "853x480 to 1280x720", "mako"}
                   && makoScalingShown(false, true, active).run == MakoScalingRun::Scaling,
               "scaling is on only when MAKO reports it active, with its sizes and method, and stays on in this run after the switch is turned off");
        expect(makoScalingShown(true, true, inactive)
                   == MakoScalingShown{MakoScalingRun::NotScaling, "MAKO does not scale: the game asks for a size MAKO did not offer it", ""},
               "switched on and reported inactive, it shows MAKO's reason");
        expect(makoScalingShown(false, true, inactive).run == MakoScalingRun::Off && makoScalingShown(false, true, none).run == MakoScalingRun::Off,
               "switched off and not reported active, it is off");
        expect(makoScalingShown(true, true, none)
                   == MakoScalingShown{MakoScalingRun::NoStatus, "MAKO has written no status file for this swapchain, so what it scales is not known", ""},
               "switched on with no status file, it says there is none and claims nothing");
        expect(makoScalingShown(true, true, unreadable) == MakoScalingShown{MakoScalingRun::NoStatus, "MAKO's status file is not a JSON object", ""},
               "a status file that cannot be read is named as that");
        expect(makoScalingShown(true, true, MakoStatusRead{{startedOff}, ""}).run == MakoScalingRun::NotStarted,
               "switched on after MAKO started without it, it waits for the next start");
        expect(makoScalingShown(true, true, MakoStatusRead{{unexplained}, ""})
                   == MakoScalingShown{MakoScalingRun::NotScaling, "MAKO does not scale, and names no reason", ""},
               "inactive with no reason from MAKO, it says so");

        const std::string ownFrames = "MAKO could not start on this swapchain and shows the game's own frames: MAKO FG is not installed: mako-fg-host is missing";
        const auto        failed    = parseMakoStatus(
            swapped(swapped(swapped(statusText("frame-generation", 3, "mako-fg", false, false, "", sizesText(1280, 720, 1280, 720), "native"),
                                    "\"phase\":\"active\",\"reason\":\"configuration\"", "\"phase\":\"failed\",\"reason\":\"swapchain-create\""),
                            "\"frame_generation_unavailable\":{\"reason\":\"offscreen-x11-window\"}", "\"frame_generation_unavailable\":null"),
                    "\"error\":null", "\"error\":\"MAKO FG is not installed: mako-fg-host is missing\""),
            problem);
        expect(failed && makoScalingShown(true, true, MakoStatusRead{{*failed}, ""}) == MakoScalingShown{MakoScalingRun::NotScaling, ownFrames, ""},
               "when MAKO reports that its start failed, Scaling is not waiting for a next start: it says MAKO shows the game's own frames, with MAKO's error");
        expect(failed && makoGenerationPaused({*failed}) == ownFrames, "and frame generation says the same instead of an unnamed pause");
        const auto applying = parseMakoStatus(swapped(statusText("frame-generation", 4, "mako-fg", false, false, "", sizesText(1280, 720, 1280, 720), "native"),
                                                      "\"phase\":\"active\",\"reason\":\"configuration\"", "\"phase\":\"failed\",\"reason\":\"configuration\""),
                                              problem);
        expect(applying && makoScalingShown(true, true, MakoStatusRead{{*applying}, ""}).run == MakoScalingRun::NotStarted,
               "a live change MAKO failed to apply is not a failed start");
    }
    expect(!makoStatusReadDue(0) && !makoStatusReadDue(119) && makoStatusReadDue(120) && !makoStatusReadDue(121) && !makoStatusReadDue(719)
               && makoStatusReadDue(720) && makoStatusReadDue(1320) && !makoStatusReadDue(1321),
           "without the overlay MAKO's status is read once a swapchain has presented 120 times, then every 600 presents");

    expect(makoGpuIdText(0xabcd, 0x2684) == "0xABCD:0x2684" && makoGpuIdText(0x1234, 0xa2) == "0x1234:0x00A2",
           "a GPU is written into MAKO's file as MAKO writes vendor and device: 0x and four upper-case hex digits each");
    expect(makoGpusWords({2}, "") == "GPU 2" && makoGpusWords({2, 3}, "") == "GPU 2 or GPU 3" && makoGpusWords({1, 2, 3}, "") == "GPU 1, GPU 2 or GPU 3"
               && makoGpusWords({}, "Another GPU") == "\"Another GPU\"",
           "the GPUs MAKO's file names are said by number, and a name no GPU has as MAKO's file gives it");
    if (generating)
    {
        const MakoGpus gpus{{"Game GPU", 0x1234, 0x0001, PciAddress{0, 0xc4, 0, 0}},
                            {{2, {"Second GPU", 0x1234, 0x00a2, PciAddress{0, 3, 0, 0}}}, {3, {"Third GPU", 0xabcd, 0x2684, PciAddress{0, 1, 0, 0}}}}};
        const MakoGpus twins{{"Game GPU", 0x1234, 0x0001, std::nullopt},
                             {{2, {"Twin GPU", 0x1234, 0x00a2, PciAddress{0, 3, 0, 0}}}, {3, {"Twin GPU", 0x1234, 0x00a2, PciAddress{0, 4, 0, 0}}}}};
        expect(!makoGpusHaveTwins(gpus) && makoGpusHaveTwins(twins), "two GPUs of one vendor and device are a pair MAKO's vendor and device form cannot tell apart");
        expect(makoGpusNamedBy("0x1234:0x00A2", gpus) == std::vector<uint32_t>{2} && makoGpusNamedBy("Third GPU", gpus) == std::vector<uint32_t>{3}
                   && makoGpusNamedBy("1:0.0", gpus) == std::vector<uint32_t>{3} && makoGpusNamedBy("0x1234:0x0001", gpus) == std::vector<uint32_t>{1},
               "MAKO's file names a GPU as MAKO matches it: by device name, by vendor and device, or by PCI bus, device and function in decimal");
        expect(makoGpusNamedBy("0x1234:0x00a2", gpus).empty() && makoGpusNamedBy("0000:01:00.0", gpus).empty() && makoGpusNamedBy("Third", gpus).empty(),
               "lower-case hex, a PCI address with its domain and part of a name match no GPU, as in MAKO");
        expect(makoGpusNamedBy("0x1234:0x00A2", twins) == std::vector<uint32_t>{2, 3}, "MAKO's vendor and device form names both GPUs of a pair");

        MakoStatus onGame = *generating;
        expect(makoGpuClaim({onGame}, gpus) == MakoGpuClaim{true, {1}, "", ""}, "generating with no GPU in MAKO's file, it generates on the game's GPU");
        expect(makoGpuClaimLine(MakoGpuClaim{true, {1}, "", ""}) == "MAKO generates frames on the game's GPU", "and says so");
        onGame.appliedGpu = "0x1234:0x0001";
        expect(makoGpuClaim({onGame}, gpus) == MakoGpuClaim{true, {1}, "0x1234:0x0001", ""}, "generating with the game's GPU named, it generates on the game's GPU");

        MakoStatus other = *generating;
        other.appliedGpu = "0x1234:0x00A2";
        expect(makoGpuClaim({other}, gpus) == MakoGpuClaim{true, {2}, "0x1234:0x00A2", ""}, "generating with another GPU named, it generates on that GPU");
        expect(makoGpuClaimLine(makoGpuClaim({other}, gpus).value_or(MakoGpuClaim{})) == "MAKO generates frames on GPU 2", "and names it by its number");
        expect(makoGpuClaimLine(makoGpuClaim({other}, twins).value_or(MakoGpuClaim{})) == "MAKO generates frames on GPU 2 or GPU 3",
               "a pair MAKO's form cannot tell apart is named as either, never as the one MAKO may not have opened");

        MakoStatus refused       = *generating;
        refused.generationActive = false;
        refused.appliedGpu       = "Third GPU";
        refused.error            = "failed to create swapchain context";
        expect(makoGpuClaim({refused}, gpus) == MakoGpuClaim{false, {3}, "Third GPU", "failed to create swapchain context"},
               "generating none with another GPU named and an error, MAKO named that GPU and failed there");
        expect(makoGpuClaimLine(makoGpuClaim({refused}, gpus).value_or(MakoGpuClaim{}))
                   == "MAKO's file names GPU 3 for frame generation, but MAKO generates none: failed to create swapchain context",
               "and says so with MAKO's error");
        MakoStatus unknown = refused;
        unknown.appliedGpu = "Another GPU";
        unknown.error      = "no suitable physical device found";
        expect(makoGpuClaimLine(makoGpuClaim({unknown}, gpus).value_or(MakoGpuClaim{}))
                   == "MAKO's file names \"Another GPU\" for frame generation, but MAKO generates none: no suitable physical device found",
               "a GPU name no GPU of the game's Vulkan has is said as MAKO's file gives it");

        MakoStatus neverStarted = refused;
        neverStarted.appliedGpu.reset();
        neverStarted.startFailed  = true;
        neverStarted.requestedGpu = "0x1234:0x00A2";
        expect(makoGpuClaim({neverStarted}, gpus) == MakoGpuClaim{false, {2}, "0x1234:0x00A2", "failed to create swapchain context"},
               "failing at the swapchain's start MAKO applies no GPU, so the one its file asks for is named");
        neverStarted.requestedGpu = "0x1234:0x0001";
        expect(!makoGpuClaim({neverStarted}, gpus), "and with the game's GPU asked for it claims nothing about the GPU");
        neverStarted.requestedGpu = "0x1234:0x00A2";
        neverStarted.startFailed  = false;
        expect(!makoGpuClaim({neverStarted}, gpus), "a GPU asked for once the game runs is not the one MAKO failed on");
        MakoStatus asked   = other;
        asked.requestedGpu = "Third GPU";
        expect(makoGpuClaim({asked}, gpus) == MakoGpuClaim{true, {2}, "0x1234:0x00A2", ""}, "while it generates, the GPU is the applied one, not one asked for since");

        MakoStatus off = refused;
        off.error.reset();
        MakoStatus failedOnGame = refused;
        failedOnGame.appliedGpu.reset();
        MakoStatus scalerOnly = other;
        scalerOnly.role       = "spatial-scaling";
        expect(!makoGpuClaim({off}, gpus) && !makoGpuClaim({failedOnGame}, gpus),
               "generating none with no error, as when switched off, or on the game's GPU, it claims nothing about the GPU");
        expect(!makoGpuClaim({}, gpus) && !makoGpuClaim({scalerOnly}, gpus), "with no status file, or only the scaling role's, it claims nothing");
        MakoStatus newer = other;
        newer.context    = refused.context + 1;
        expect(makoGpuClaim({refused, newer}, gpus) == MakoGpuClaim{true, {2}, "0x1234:0x00A2", ""}, "of two swapchains of the same size the newer one's status is taken");
    }

    expect(makoScalingInactiveWords("factor-not-upscaling") == "MAKO does not scale: the factor is 1x, which scales nothing"
               && makoScalingInactiveWords("application-extent-override-no-source-presentation-split")
                      == "MAKO does not scale: the game asks for the window's full size, not the smaller size MAKO offers it"
               && makoScalingInactiveWords("swapchain-format-unsupported") == "MAKO does not scale, and names the reason swapchain-format-unsupported",
           "a reason this card has words for is said in them, and any other is named as MAKO names it");

    expect(makoFactorEffect(1.5f, false, 1920, 1080) == "At 1.50x the game draws at 1280x720 and MAKO scales it up to the 1920x1080 window",
           "in a window the game draws at the window's size divided by the factor");
    expect(makoFactorEffect(2.0f, false, 1366, 768) == "At 2.00x the game draws at 682x384 and MAKO scales it up to the 1366x768 window",
           "MAKO rounds the game's size down to an even number, as its own scaledSourceDimension does");
    expect(makoFactorEffect(1.33f, false, 2560, 1440) == "At 1.33x the game draws at 1924x1082 and MAKO scales it up to the 2560x1440 window",
           "the division is by the factor as MAKO stores it, then floored and made even");
    expect(makoFactorEffect(1.5f, true, 1280, 720) == "At 1.50x MAKO presents the game's 1280x720 at up to 1920x1080, as far as gamescope's output allows",
           "under gamescope the game keeps its size and MAKO presents it larger, up to gamescope's limit");
    expect(makoFactorEffect(1.0f, false, 1920, 1080) == "At 1.00x MAKO scales nothing" && makoFactorEffect(1.5f, false, 0, 0) == "At 1.50x MAKO scales nothing",
           "a factor of 1, or no size to scale, scales nothing");

    const std::string folder = (work / "runtime-state").string();
    expect(readMakoStatus((work / "missing").string(), 4242, 77, 1280, 720).ofSwapchain.empty() && readMakoStatus((work / "missing").string(), 4242, 77, 1280, 720).problem.empty(),
           "a status folder MAKO has not made yet is no status and no problem");
    write(work / "runtime-state" / "4242-77-frame-generation-1.json", scalingText);
    write(work / "runtime-state" / "4242-77-frame-generation-1.json.lock", "");
    write(work / "runtime-state" / "4242-77-frame-generation-2.json", statusText("frame-generation", 2, "mako-fg", true, true, "", sizesText(640, 360, 1920, 1080), "mako"));
    write(work / "runtime-state" / "4243-77-frame-generation-7.json", nativeText);
    const MakoStatusRead mine = readMakoStatus(folder, 4242, 77, 1280, 720);
    expect(mine.ofSwapchain.size() == 1 && mine.ofSwapchain[0].context == 1 && mine.problem.empty(),
           "of this process's status files the one of this swapchain's size is read, and no other process's");
    expect(readMakoStatus(folder, 4242, 77, 800, 600).ofSwapchain.empty() && readMakoStatus(folder, 4242, 77, 800, 600).problem.empty(),
           "a swapchain none of them names has no status");
    expect(readMakoStatus(folder, 4243, 77, 1280, 720).ofSwapchain.size() == 1 && readMakoStatus(folder, 4242, 78, 1280, 720).ofSwapchain.empty(),
           "each process reads its own, by process id and start time");
    write(work / "runtime-state" / "4244-77-frame-generation-1.json", "{\"role\":");
    expect(readMakoStatus(folder, 4244, 77, 1280, 720).ofSwapchain.empty() && readMakoStatus(folder, 4244, 77, 1280, 720).problem == "MAKO's status file is not a JSON object",
           "a status file that is cut short is a problem with its reason, not a status");
    write(work / "runtime-state" / "4244-77-frame-generation-2.json", scalingText);
    expect(readMakoStatus(folder, 4244, 77, 1280, 720).ofSwapchain.size() == 1 && readMakoStatus(folder, 4244, 77, 1280, 720).problem.empty(),
           "and is no problem once another file of the process gives this swapchain's status");
    expect(thisProcessStartTicks() != 0, "this process's start time is read from /proc, as MAKO reads it to name its status file");

    if (failures != 0)
    {
        std::printf("%d mako-status check(s) failed\n", failures);
        return 1;
    }
    return 0;
}
