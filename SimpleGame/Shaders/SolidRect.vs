#version 330
layout(location = 0) in vec2 a_LocalPosition;
layout(location = 1) in vec2 a_CornerA;
layout(location = 2) in vec2 a_CornerB;
layout(location = 3) in vec2 a_CornerC;
layout(location = 4) in vec2 a_CornerD;
layout(location = 5) in vec4 a_Color;
layout(location = 6) in float a_Emission;
uniform vec2 u_Viewport;
out vec4 v_Color;
out float v_Emission;

void main()
{
    // Mesh vertices stay in GPU memory; each instance supplies its screen-space corners.
    vec2 top = mix(a_CornerA, a_CornerB, a_LocalPosition.x);
    vec2 bottom = mix(a_CornerD, a_CornerC, a_LocalPosition.x);
    vec2 position = mix(top, bottom, a_LocalPosition.y);
    gl_Position = vec4(
        position.x / u_Viewport.x * 2.0 - 1.0, 1.0 - position.y / u_Viewport.y * 2.0, 0.0, 1.0);
    v_Color = a_Color;
    v_Emission = a_Emission;
}
