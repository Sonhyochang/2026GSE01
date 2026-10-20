# Asset loader dependencies

These headers are vendored. Runtime loading and building do not download packages.
Original license notices remain beside each library. Third-party sources are excluded from formatting.

| Library | Pinned revision | License | Official source |
|---|---|---|---|
| cgltf | 85cd62382dfea638278962690cf515023f33ed00 | MIT, see cgltf/LICENSE | https://github.com/jkuhlmann/cgltf |
| nlohmann/json | v3.12.0 | MIT, see nlohmann/LICENSE.MIT and header notices | https://github.com/nlohmann/json |

cgltf implements glTF/GLB parsing and accessor decoding. nlohmann/json reads the asset catalog and NPC appearance presets.
cgltf is compiled with CGLTF_IMPLEMENTATION in GltfAsset.cpp only.
