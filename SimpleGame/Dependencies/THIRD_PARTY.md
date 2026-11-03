# Asset loader dependencies

These headers are vendored. Runtime loading and building do not download packages.
Original license notices remain beside each library. Third-party sources are excluded from formatting.

| Library | Pinned revision | License | Official source |
|---|---|---|---|
| cgltf | 85cd62382dfea638278962690cf515023f33ed00 | MIT, see cgltf/LICENSE | https://github.com/jkuhlmann/cgltf |
| nlohmann/json | v3.12.0 | MIT, see nlohmann/LICENSE.MIT and header notices | https://github.com/nlohmann/json |

cgltf implements glTF/GLB parsing and accessor decoding. nlohmann/json reads the asset catalog and NPC appearance presets.
cgltf is compiled with CGLTF_IMPLEMENTATION in GltfAsset.cpp only.

GLFW 3.4 sources are vendored in GLFW/3.4, with the original LICENSE.md. GLFW/GLFW.props builds the Win32 implementation into the game for each platform/configuration. See GLFW/README.md.

GLEW 2.2.0 official source distribution is vendored in GLEW/2.2.0, including LICENSE.txt and generated headers. GLEW/GLEW.props compiles it statically with the application CRT; legacy glew32*.lib files are no longer linked.
