#version 330
in vec2 v_UV;
layout(location = 0) out vec4 FragColor;
uniform sampler2D u_Source;
uniform vec2 u_Texel;
uniform vec2 u_Direction;
uniform int u_Mode; // 0: downsample scene, 1: soft-knee bright extraction, 2: Gaussian blur
uniform float u_Threshold;

vec3 sourceColor(vec2 uv)
{
    vec3 c = max(texture(u_Source, uv).rgb, vec3(0.0));
    if (u_Mode == 1)
    {
        float brightness = max(c.r, max(c.g, c.b));
        float knee = max(u_Threshold * 0.5, 0.0001);
        float soft = clamp(brightness - u_Threshold + knee, 0.0, 2.0 * knee);
        soft = soft * soft / (4.0 * knee);
        c *= max(brightness - u_Threshold, soft) / max(brightness, 0.0001);
    }
    return c;
}

void main()
{
    vec3 color;
    if (u_Mode == 2)
    {
        vec2 stepUV = u_Direction * u_Texel;
        color = sourceColor(v_UV) * 0.227027;
        color += sourceColor(v_UV + stepUV * 1.384615) * 0.316216;
        color += sourceColor(v_UV - stepUV * 1.384615) * 0.316216;
        color += sourceColor(v_UV + stepUV * 3.230769) * 0.070270;
        color += sourceColor(v_UV - stepUV * 3.230769) * 0.070270;
    }
    else
    {
        vec2 d = u_Texel * 0.5;
        color = (sourceColor(v_UV + vec2(-d.x, -d.y)) + sourceColor(v_UV + vec2(d.x, -d.y)) +
                 sourceColor(v_UV + vec2(-d.x, d.y)) + sourceColor(v_UV + vec2(d.x, d.y))) *
                0.25;
    }
    FragColor = vec4(color, 1.0);
}
