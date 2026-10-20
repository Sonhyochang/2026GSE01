#version 330
in vec4 v_Color;
in vec3 v_Normal;
in vec3 v_Emission;
in float v_Cutoff;
in float v_Unlit;
uniform bool u_Hdr;
layout(location = 0) out vec4 FragColor;

void main()
{
    if (v_Cutoff >= 0 && v_Color.a < v_Cutoff) discard;
    vec3 normal = length(v_Normal) > 0.00001 ? normalize(v_Normal) : vec3(0, 1, 0);
    if (!gl_FrontFacing) normal = -normal;
    float light = v_Unlit > 0.5 ? 1 : 0.48 + 0.52 * max(dot(normal, normalize(vec3(-0.4, 0.85, 0.35))), 0);
    vec3 color = max(v_Color.rgb * light + v_Emission, vec3(0));
    if (!u_Hdr)
    {
        color = mix(color * 12.92, 1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), color));
    }
    FragColor = vec4(color, v_Color.a);
}
