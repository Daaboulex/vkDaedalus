#include "overlay/overlay_colour.hpp"

#include <cstdio>

using namespace vkBasalt;

static int failures = 0;

static void expect(bool condition, const char* what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what);
    failures++;
}

int main()
{
    expect(overlayEncodingFor(false, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) == OverlayEncoding::Srgb,
           "an sRGB swapchain in a format that stores what is written takes the overlay's sRGB colours as they are");
    expect(overlayEncodingFor(true, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) == OverlayEncoding::LinearSrgb,
           "a format that encodes sRGB on write gets linear colours, or the overlay is encoded twice and comes out too bright");
    expect(overlayEncodingFor(false, VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT) == OverlayEncoding::ScRgb, "scRGB gets linear colours scaled to the SDR white");
    expect(overlayEncodingFor(false, VK_COLOR_SPACE_HDR10_ST2084_EXT) == OverlayEncoding::Hdr10Pq, "HDR10 gets BT.2020 colours in PQ at the SDR white");
    expect(!overlayEncodingFor(false, VK_COLOR_SPACE_HDR10_HLG_EXT) && !overlayEncodingFor(false, VK_COLOR_SPACE_BT2020_LINEAR_EXT)
               && !overlayEncodingFor(false, VK_COLOR_SPACE_PASS_THROUGH_EXT),
           "a colour space the overlay has no conversion for is named as such, so the layer can say so");
    if (failures != 0)
        return 1;
    std::printf("OK: the overlay's encoding follows the swapchain's colour space and whether its format encodes sRGB\n");
    return 0;
}
