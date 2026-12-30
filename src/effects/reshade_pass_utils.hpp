#ifndef RESHADE_PASS_UTILS_HPP_INCLUDED
#define RESHADE_PASS_UTILS_HPP_INCLUDED

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "reshade/effect_module.hpp"

namespace vkBasalt
{
    inline bool writesReshadeBackBuffer(const reshadefx::effect::pass& pass)
    {
        return pass.cs_entry_point.empty() && pass.render_target_names[0].empty();
    }

    inline std::size_t countReshadeBackBufferWrites(const reshadefx::effect::technique& technique)
    {
        std::size_t count = 0;
        for (const auto& pass : technique.passes)
        {
            if (writesReshadeBackBuffer(pass))
                ++count;
        }
        return count;
    }

    inline std::vector<std::string> texturesComputeWrites(const reshadefx::effect::effect_module& module, const reshadefx::effect::pass& pass)
    {
        std::vector<std::string> written;
        for (const auto& binding : pass.storage_bindings)
        {
            const std::string& name = module.storages[binding.index].texture_name;
            if (std::find(written.begin(), written.end(), name) == written.end())
                written.push_back(name);
        }
        return written;
    }

    constexpr uint32_t capabilityReadWithoutFormat  = 55;
    constexpr uint32_t capabilityWriteWithoutFormat = 56;

    inline bool spirvDeclaresCapability(const std::vector<uint32_t>& words, uint32_t capability)
    {
        constexpr uint32_t opCapability = 17;
        for (std::size_t at = 5; at + 1 < words.size() && words[at] == (2u << 16 | opCapability); at += 2)
        {
            if (words[at + 1] == capability)
                return true;
        }
        return false;
    }

    inline std::string formatLessAccessProblem(const std::vector<uint32_t>& words, bool canRead, bool canWrite)
    {
        if (!canRead && spirvDeclaresCapability(words, capabilityReadWithoutFormat))
            return "reads an image whose format it does not name, which this GPU lacks (shaderStorageImageReadWithoutFormat)";
        if (!canWrite && spirvDeclaresCapability(words, capabilityWriteWithoutFormat))
            return "writes an image whose format it does not name, which this GPU lacks (shaderStorageImageWriteWithoutFormat)";
        return {};
    }

    inline std::optional<std::vector<uint32_t>> spirvExecutionMode(const std::vector<uint32_t>& words, uint32_t mode)
    {
        constexpr uint32_t opExecutionMode = 16;
        for (std::size_t at = 5; at < words.size();)
        {
            const uint32_t length = words[at] >> 16;
            if (length == 0 || at + length > words.size())
                return std::nullopt;
            if ((words[at] & 0xffffu) == opExecutionMode && length >= 3 && words[at + 2] == mode)
                return std::vector<uint32_t>(words.begin() + at + 3, words.begin() + at + length);
            at += length;
        }
        return std::nullopt;
    }

    inline std::optional<std::array<uint32_t, 3>> spirvLocalSize(const std::vector<uint32_t>& words)
    {
        constexpr uint32_t executionModeLocalSize = 17;
        const auto         size                   = spirvExecutionMode(words, executionModeLocalSize);
        if (!size || size->size() != 3)
            return std::nullopt;
        return std::array<uint32_t, 3>{(*size)[0], (*size)[1], (*size)[2]};
    }

    inline bool spirvWritesDepth(const std::vector<uint32_t>& words)
    {
        constexpr uint32_t executionModeDepthReplacing = 12;
        return spirvExecutionMode(words, executionModeDepthReplacing).has_value();
    }

    inline bool spirvWritesColor(const std::vector<uint32_t>& words)
    {
        constexpr uint32_t    opVariable         = 59;
        constexpr uint32_t    opDecorate         = 71;
        constexpr uint32_t    decorationLocation = 30;
        constexpr uint32_t    storageClassOutput = 3;
        std::vector<uint32_t> atLocationZero;
        for (std::size_t at = 5; at < words.size();)
        {
            const uint32_t length = words[at] >> 16;
            const uint32_t op     = words[at] & 0xffffu;
            if (length == 0 || at + length > words.size())
                return false;
            if (op == opDecorate && length == 4 && words[at + 2] == decorationLocation && words[at + 3] == 0)
                atLocationZero.push_back(words[at + 1]);
            if (op == opVariable && length >= 4 && words[at + 3] == storageClassOutput
                && std::find(atLocationZero.begin(), atLocationZero.end(), words[at + 2]) != atLocationZero.end())
                return true;
            at += length;
        }
        return false;
    }

    inline bool depthMarksWhatItDraws(const std::vector<uint32_t>& pixelShader)
    {
        return spirvWritesColor(pixelShader) && !spirvWritesDepth(pixelShader);
    }

    enum class PictureUnderPass
    {
        notNeeded,
        drawnFirst,
        drawnWhereThePassLeftIt
    };

    // why: ReShade draws a screen pass onto the picture itself, here the pass draws to another image
    inline PictureUnderPass pictureUnder(const reshadefx::effect::pass& pass, bool markedByDepth)
    {
        if (!writesReshadeBackBuffer(pass) || pass.clear_render_targets)
            return PictureUnderPass::notNeeded;
        const bool keepsPartOfEachPixel = pass.blend_enable[0] || (pass.render_target_write_mask[0] & 0xF) != 0xF;
        return markedByDepth && !keepsPartOfEachPixel ? PictureUnderPass::drawnWhereThePassLeftIt : PictureUnderPass::drawnFirst;
    }
}

#endif
