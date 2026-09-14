#version 330
out vec2 v_UV;

void main()
{
    // One oversized triangle covers the target without a seam or a vertex buffer.
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    v_UV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
