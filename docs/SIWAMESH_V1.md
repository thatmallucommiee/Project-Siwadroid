# SiwaMesh v1 intermediate mesh format

SiwaMesh is a versioned intermediate format for moving validated static meshes from host-side conversion tools into the SiwaDroid runtime. It is not an Assassin's Creed Origins archive format and does not decode .forge resources.

## Binary layout

All fields are little-endian. The 16-byte header contains: 4-byte magic `SDM1`, u16 version (1), u16 flags (0), u32 vertex count, and u32 index count. Each vertex is eight f32 values: position.xyz, normal.xyz, uv.xy (32 bytes). Each index is a u32 zero-based vertex index (4 bytes).

Limits: 1–1,000,000 vertices; 1–3,000,000 indices; index count must be divisible by three. The file must end exactly after the final index. Truncated/trailing payloads, non-finite vertex values, unsupported flags/versions, and out-of-range indices are rejected.

## Converter

    python tools/asset_pipeline/siwamesh.py input.obj output.sdm

Supports OBJ positions, texture coordinates, normals, positive/negative indices, and polygon fan triangulation. Missing UVs become (0,0); missing normals receive a flat face normal. Materials, groups, smoothing directives, and animation are not represented in v1.

## Tests

    python -m unittest discover -s tools/asset_pipeline/tests -v

This is a host-side conversion foundation. The Android Vulkan runtime does not yet load SiwaMesh files; that integration and an Origins-derived asset proof remain separate milestones.
