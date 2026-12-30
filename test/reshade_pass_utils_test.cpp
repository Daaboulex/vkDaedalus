#include "effects/reshade_pass_utils.hpp"

#include <cstdio>
#include <vector>

using namespace vkBasalt;

int main()
{
    reshadefx::effect::pass compute;
    compute.cs_entry_point = "Compute";

    reshadefx::effect::pass backbuffer;
    backbuffer.vs_entry_point = "VS";
    backbuffer.ps_entry_point = "PS";

    reshadefx::effect::pass auxiliary = backbuffer;
    auxiliary.render_target_names[0] = "AuxiliaryTexture";

    reshadefx::effect::technique technique;
    technique.passes = {compute, compute, compute, compute, compute, backbuffer, auxiliary};

    if (writesReshadeBackBuffer(compute))
    {
        std::puts("compute pass was incorrectly counted as a backbuffer write");
        return 1;
    }
    if (!writesReshadeBackBuffer(backbuffer))
    {
        std::puts("graphics backbuffer pass was not counted");
        return 1;
    }
    if (writesReshadeBackBuffer(auxiliary))
    {
        std::puts("auxiliary render-target pass was incorrectly counted as a backbuffer write");
        return 1;
    }
    if (countReshadeBackBufferWrites(technique) != 1)
    {
        std::puts("mixed technique did not report exactly one backbuffer write");
        return 1;
    }

    const std::vector<uint32_t> header = {0x07230203u, 0x00010300u, 0u, 100u, 0u};
    std::vector<uint32_t> computeModule = header;
    computeModule.insert(computeModule.end(), {(2u << 16) | 17u, 1u});
    computeModule.insert(computeModule.end(), {(6u << 16) | 16u, 4u, 17u, 2048u, 4u, 1u});
    const auto localSize = spirvLocalSize(computeModule);
    if (!localSize || (*localSize)[0] != 2048u || (*localSize)[1] != 4u || (*localSize)[2] != 1u)
    {
        std::puts("the compute module's LocalSize 2048 4 1 was not read");
        return 1;
    }
    std::vector<uint32_t> truncated = header;
    truncated.insert(truncated.end(), {(6u << 16) | 16u, 4u, 17u});
    if (spirvLocalSize(truncated))
    {
        std::puts("a LocalSize instruction running past the module's end was read");
        return 1;
    }

    reshadefx::effect::effect_module stored;
    stored.storages.resize(3);
    stored.storages[0].texture_name = "Unwritten";
    stored.storages[1].texture_name = "Written";
    stored.storages[2].texture_name = "Written";
    reshadefx::effect::pass writer = compute;
    writer.storage_bindings        = {{1, 0}, {2, 1}};
    if (texturesComputeWrites(stored, writer) != std::vector<std::string>{"Written"} || !texturesComputeWrites(stored, compute).empty())
    {
        std::puts("a compute pass was not given each texture it writes exactly once");
        return 1;
    }

    std::vector<uint32_t> depthModule = header;
    depthModule.insert(depthModule.end(), {(3u << 16) | 16u, 4u, 7u});
    if (spirvWritesDepth(depthModule) || spirvWritesDepth(computeModule))
    {
        std::puts("a shader that leaves the depth alone was read as one that writes it");
        return 1;
    }
    depthModule.insert(depthModule.end(), {(3u << 16) | 16u, 4u, 12u});
    if (!spirvWritesDepth(depthModule))
    {
        std::puts("the DepthReplacing mode of a shader that writes its depth was not read");
        return 1;
    }

    const uint32_t              location = 30u, output = 3u, input = 1u, function = 7u;
    const std::vector<uint32_t> colorAtZero   = {(4u << 16) | 71u, 9u, location, 0u, (4u << 16) | 59u, 2u, 9u, output};
    const std::vector<uint32_t> colorAtOne    = {(4u << 16) | 71u, 9u, location, 1u, (4u << 16) | 59u, 2u, 9u, output};
    const std::vector<uint32_t> readsAtZero   = {(4u << 16) | 71u, 9u, location, 0u, (4u << 16) | 59u, 2u, 9u, input};
    const std::vector<uint32_t> anotherOutput = {(4u << 16) | 71u, 9u, location, 0u, (4u << 16) | 59u, 2u, 8u, output, (4u << 16) | 59u, 2u, 9u, function};
    const auto                  pixelShader   = [&](const std::vector<uint32_t>& body, bool writesDepth) {
        std::vector<uint32_t> words = writesDepth ? depthModule : header;
        words.insert(words.end(), body.begin(), body.end());
        return words;
    };
    if (!spirvWritesColor(pixelShader(colorAtZero, false)))
    {
        std::puts("an output at location 0 was not seen as the color of the first render target");
        return 1;
    }
    for (const auto* body : {&colorAtOne, &readsAtZero, &anotherOutput})
    {
        if (spirvWritesColor(pixelShader(*body, false)))
        {
            std::puts("a shader without an output at location 0 was seen as one that writes the first render target");
            return 1;
        }
    }
    if (!depthMarksWhatItDraws(pixelShader(colorAtZero, false)) || depthMarksWhatItDraws(pixelShader(colorAtZero, true))
        || depthMarksWhatItDraws(pixelShader(colorAtOne, false)))
    {
        std::puts("only a pixel shader that writes a color and leaves the depth alone is marked by depth");
        return 1;
    }

    reshadefx::effect::pass cleared = backbuffer, blended = backbuffer, masked = backbuffer, wholeMask = backbuffer;
    cleared.clear_render_targets          = true;
    blended.blend_enable[0]               = true;
    masked.render_target_write_mask[0]    = 0x7;
    wholeMask.render_target_write_mask[0] = 0xFF;
    const struct
    {
        const char*                    name;
        const reshadefx::effect::pass& pass;
        bool                           markedByDepth;
        PictureUnderPass               want;
    } cases[] = {
        {"a compute pass", compute, true, PictureUnderPass::notNeeded},
        {"a pass to a texture", auxiliary, true, PictureUnderPass::notNeeded},
        {"a screen pass that clears first", cleared, true, PictureUnderPass::notNeeded},
        {"a plain screen pass", backbuffer, true, PictureUnderPass::drawnWhereThePassLeftIt},
        {"a screen pass with every mask bit set", wholeMask, true, PictureUnderPass::drawnWhereThePassLeftIt},
        {"a screen pass that blends", blended, true, PictureUnderPass::drawnFirst},
        {"a screen pass that writes red, green and blue only", masked, true, PictureUnderPass::drawnFirst},
        {"a screen pass depth cannot mark", backbuffer, false, PictureUnderPass::drawnFirst},
    };
    for (const auto& [name, pass, markedByDepth, want] : cases)
    {
        if (pictureUnder(pass, markedByDepth) != want)
        {
            std::printf("%s gets the picture under it at the wrong moment\n", name);
            return 1;
        }
    }

    const std::vector<uint32_t> head{0x07230203, 0x10300, 0, 9, 0, 2u << 16 | 17, 1};
    std::vector<uint32_t>       reads = head, writes = head, readsLate = head;
    reads.insert(reads.end(), {2u << 16 | 17, 55});
    writes.insert(writes.end(), {2u << 16 | 17, 56});
    readsLate.insert(readsLate.end(), {3u << 16 | 14, 0, 1, 2u << 16 | 17, 55});
    const struct
    {
        const char*                  name;
        const std::vector<uint32_t>& words;
        bool                         canRead;
        bool                         canWrite;
        const char*                  want;
    } accesses[] = {
        {"a shader that names every format", head, false, false, ""},
        {"a read on a GPU that only writes", reads, false, true, "shaderStorageImageReadWithoutFormat"},
        {"a read on a GPU that reads", reads, true, false, ""},
        {"a write on a GPU that only writes", writes, false, true, ""},
        {"a write on a GPU that only reads", writes, true, false, "shaderStorageImageWriteWithoutFormat"},
        {"words after the capability list", readsLate, false, false, ""},
    };
    for (const auto& [name, words, canRead, canWrite, want] : accesses)
    {
        const std::string got = formatLessAccessProblem(words, canRead, canWrite);
        if (*want == '\0' ? !got.empty() : got.find(want) == std::string::npos)
        {
            std::printf("%s: got \"%s\", want \"%s\"\n", name, got.c_str(), want);
            return 1;
        }
    }

    std::puts("ReShade pass accounting: all assertions passed");
    return 0;
}
