#version 330
layout(location = 1) in vec4 i_Origin;
layout(location = 2) in vec4 i_Rotation;
layout(location = 3) in ivec4 i_Geometry;
layout(location = 4) in vec4 i_Cloth;
layout(location = 5) in vec4 i_Skin;
layout(location = 6) in vec4 i_Tint;
layout(location = 7) in mat4 i_Node;
uniform samplerBuffer u_Vertices;
uniform samplerBuffer u_Poses;
uniform vec2 u_Viewport;
out vec4 v_Color;
out vec3 v_Normal;
out vec3 v_Emission;
out float v_Cutoff;
out float v_Unlit;

mat4 joint(int index)
{
    int first = (i_Geometry.z + clamp(index, 0, i_Geometry.w - 1)) * 4;
    return mat4(texelFetch(u_Poses, first), texelFetch(u_Poses, first + 1),
                texelFetch(u_Poses, first + 2), texelFetch(u_Poses, first + 3));
}

void main()
{
    if (gl_VertexID >= i_Geometry.y)
    {
        gl_Position = vec4(2, 2, 2, 1);
        v_Color = vec4(0);
        v_Normal = vec3(0, 1, 0);
        v_Emission = vec3(0);
        v_Cutoff = -1;
        v_Unlit = 0;
        return;
    }
    int first = (i_Geometry.x + gl_VertexID) * 8;
    vec4 position = texelFetch(u_Vertices, first);
    vec4 normal = texelFetch(u_Vertices, first + 1);
    vec4 color = texelFetch(u_Vertices, first + 2);
    vec4 emission = texelFetch(u_Vertices, first + 3);
    mat4 transform = i_Node;
    if (i_Geometry.w > 0)
    {
        vec4 joints0 = texelFetch(u_Vertices, first + 4);
        vec4 joints1 = texelFetch(u_Vertices, first + 5);
        vec4 weights0 = texelFetch(u_Vertices, first + 6);
        vec4 weights1 = texelFetch(u_Vertices, first + 7);
        transform = mat4(0);
        for (int i = 0; i < 4; ++i)
        {
            if (weights0[i] > 0) transform += weights0[i] * joint(int(joints0[i]));
            if (weights1[i] > 0) transform += weights1[i] * joint(int(joints1[i]));
        }
    }
    vec3 local = (transform * vec4(position.xyz, 1)).xyz;
    vec3 n = normal.xyz;
    mat3 basis = mat3(transform);
    if (abs(determinant(basis)) > 0.000001) n = transpose(inverse(basis)) * n;
    float c = i_Rotation.x;
    float s = i_Rotation.y;
    // glTF: Y up, +Z forward. World: X/Y ground plane, pixel elevation up.
    vec3 world = vec3(c * local.x + s * local.z, -s * local.x + c * local.z, local.y);
    vec2 screen = i_Origin.xy + vec2((world.x - world.y) * 32,
                                    (world.x + world.y) * 16 - world.z * 32) * i_Origin.z;
    float depth = -(i_Origin.w + (world.x + world.y + world.z) * i_Rotation.z) / 1024;
    gl_Position = vec4(screen.x / u_Viewport.x * 2 - 1, 1 - screen.y / u_Viewport.y * 2, depth, 1);
    if (position.w == 1 && i_Cloth.w > 0) color.rgb = i_Cloth.rgb;
    if (position.w == 2 && i_Skin.w > 0) color.rgb = i_Skin.rgb;
    v_Color = color * i_Tint;
    v_Normal = vec3(c*n.x + s*n.z, n.y, -s*n.x + c*n.z);
    v_Emission = emission.rgb;
    v_Cutoff = emission.w;
    v_Unlit = normal.w;
}
