#version 450

layout(set = 3, binding = 0) uniform sampler2D picture;

layout(location = 0) out vec4 fragColor;

void main()
{
    fragColor = texelFetch(picture, ivec2(gl_FragCoord.xy), 0);
}
