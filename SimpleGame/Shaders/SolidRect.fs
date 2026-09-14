#version 330
in vec4 v_Color;
in float v_Emission;
uniform bool u_LinearOutput;
layout(location = 0) out vec4 FragColor;

void main()
{
    vec3 c = max(v_Color.rgb, vec3(0.0));
    if (u_LinearOutput)
    {
        c = mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
        c *= max(v_Emission, 0.0);
    }
    FragColor = vec4(c, v_Color.a);
}
