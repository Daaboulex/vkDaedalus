#version 450

layout(set = 0, binding = 0) uniform sampler2D overlayTexture;

layout(push_constant) uniform Colour
{
    layout(offset = 16) int encoding;
    float sdrWhiteNits;
} colour;

layout(location = 0) in vec4 fragmentColour;
layout(location = 1) in vec2 fragmentUv;

layout(location = 0) out vec4 outColour;

const int encodingLinearSrgb = 1;
const int encodingScRgb      = 2;
const int encodingHdr10Pq    = 3;

const float scRgbNitsAtOne = 80.0;
const float pqPeakNits     = 10000.0;

const mat3 bt709ToBt2020 = mat3(0.627404, 0.069097, 0.016391, 0.329283, 0.919540, 0.088013, 0.043313, 0.011362, 0.895595);

vec3 linearFromSrgb(vec3 encoded)
{
    return mix(encoded / 12.92, pow((encoded + 0.055) / 1.055, vec3(2.4)), greaterThan(encoded, vec3(0.04045)));
}

vec3 pqFromNits(vec3 nits)
{
    const vec3 y = pow(nits / pqPeakNits, vec3(0.1593017578125));
    return pow((0.8359375 + 18.8515625 * y) / (1.0 + 18.6875 * y), vec3(78.84375));
}

void main()
{
    const vec4 drawn = fragmentColour * texture(overlayTexture, fragmentUv);
    vec3       rgb   = drawn.rgb;
    if (colour.encoding == encodingLinearSrgb)
        rgb = linearFromSrgb(rgb);
    else if (colour.encoding == encodingScRgb)
        rgb = linearFromSrgb(rgb) * (colour.sdrWhiteNits / scRgbNitsAtOne);
    else if (colour.encoding == encodingHdr10Pq)
        rgb = pqFromNits(bt709ToBt2020 * linearFromSrgb(rgb) * colour.sdrWhiteNits);
    outColour = vec4(rgb, drawn.a);
}
