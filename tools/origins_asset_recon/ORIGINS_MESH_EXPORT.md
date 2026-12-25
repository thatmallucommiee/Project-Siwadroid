# Origins mesh geometry export

The Origins-specific exporter reads a decoded `Mesh` resource (the `block-001.decoded.bin` output from the Oodle resource decoder) and writes a Wavefront OBJ.

## Usage

```bash
python tools/origins_asset_recon/export_origins_mesh.py \
  LOD0/block-001.decoded.bin \
  --output EGY_RUI_Block_Stone_02A_LOD0.obj
```

The parser is based on the Origins mesh layout used by the Blacksmith Origins importer. It validates resource identifiers, submesh counts, buffer bounds, supported vertex strides, and local triangle indices. Unsupported layouts fail closed; the exporter does not guess offsets.

The current validated sample is `EGY_RUI_Block_Stone_02A_LOD0` through `LOD3`. It contains two submeshes in LOD0–LOD2 and one in LOD3. Degenerate triangles are omitted from OBJ output. Material assignment, texture binding, skeleton/skin data, and collision data are not exported yet.

This is an offline asset-conversion tool. It is not part of the Android runtime and does not constitute a playable game port.
