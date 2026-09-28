#version 330
layout(location = 1) in vec2 a_CornerA;
layout(location = 2) in vec2 a_CornerB;
layout(location = 3) in vec2 a_CornerC;
layout(location = 4) in vec2 a_CornerD;
layout(location = 5) in vec4 a_Color;
layout(location = 6) in float a_Emission;
layout(location = 7) in ivec2 a_MeshRange;
layout(location = 8) in float a_StrokeWidth;
uniform samplerBuffer u_MeshVertices;
uniform vec2 u_Viewport;
out vec4 v_Color;
out float v_Emission;

void main()
{
    // Each mesh count is a multiple of three. Padding repeats the final vertex,
    // producing zero-area triangles while preserving instance/painter order.
    int index = a_MeshRange.x + min(gl_VertexID, a_MeshRange.y - 1);
    vec4 vertex = texelFetch(u_MeshVertices, index);
    vec2 top = mix(a_CornerA, a_CornerB, vertex.x);
    vec2 bottom = mix(a_CornerD, a_CornerC, vertex.x);
    vec2 position = mix(top, bottom, vertex.y);
    vec2 tangent = (a_CornerB - a_CornerA) * vertex.z + (a_CornerD - a_CornerA) * vertex.w;
    float tangentLength = length(tangent);
    if (tangentLength > 0.000001)
    {
        position += vec2(-tangent.y, tangent.x) / tangentLength * a_StrokeWidth * 0.5;
    }
    gl_Position = vec4(
        position.x / u_Viewport.x * 2.0 - 1.0, 1.0 - position.y / u_Viewport.y * 2.0, 0.0, 1.0);
    v_Color = a_Color;
    v_Emission = a_Emission;
}
