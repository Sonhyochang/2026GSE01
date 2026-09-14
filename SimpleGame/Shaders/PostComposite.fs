#version 330
in vec2 v_UV;
layout(location = 0) out vec4 FragColor;
uniform sampler2D u_Scene;
uniform sampler2D u_Blurred;
uniform sampler2D u_Bloom;
uniform float u_Exposure;
uniform float u_BloomStrength;
uniform float u_VignetteStrength;
uniform float u_EdgeBlurStrength;

vec3 linearToDisplay(vec3 c)
{
    return mix(c * 12.92,
               1.055 * pow(max(c, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055,
               step(vec3(0.0031308), c));
}

void main()
{
    // Relative screen coordinates form a soft ellipse at any aspect ratio.
    float radius = length(v_UV * 2.0 - 1.0);
    float edge = smoothstep(0.42, 1.25, radius);
    vec3 hdr = mix(texture(u_Scene, v_UV).rgb,
                   texture(u_Blurred, v_UV).rgb,
                   edge * clamp(u_EdgeBlurStrength, 0.0, 1.0));
    hdr += texture(u_Bloom, v_UV).rgb * u_BloomStrength;
    hdr *= 1.0 - smoothstep(0.40, 1.35, radius) * clamp(u_VignetteStrength, 0.0, 1.0);
    // HDR intermediate -> SDR display. This does not enable HDR10 monitor output.
    vec3 mapped = vec3(1.0) - exp(-max(hdr, vec3(0.0)) * max(u_Exposure, 0.01));
    FragColor = vec4(linearToDisplay(mapped), 1.0);
}
