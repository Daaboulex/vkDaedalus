#pragma once

#include <cstdint>
#include <optional>

#include "vulkan_include.hpp"

namespace vkBasalt
{
    enum class OverlayEncoding : int32_t
    {
        Srgb       = 0,
        LinearSrgb = 1,
        ScRgb      = 2,
        Hdr10Pq    = 3
    };

    inline std::optional<OverlayEncoding> overlayEncodingFor(bool formatEncodesSrgb, VkColorSpaceKHR colourSpace)
    {
        switch (colourSpace)
        {
            case VK_COLOR_SPACE_SRGB_NONLINEAR_KHR: return formatEncodesSrgb ? OverlayEncoding::LinearSrgb : OverlayEncoding::Srgb;
            case VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT: return OverlayEncoding::ScRgb;
            case VK_COLOR_SPACE_HDR10_ST2084_EXT: return OverlayEncoding::Hdr10Pq;
            default: return std::nullopt;
        }
    }
}
