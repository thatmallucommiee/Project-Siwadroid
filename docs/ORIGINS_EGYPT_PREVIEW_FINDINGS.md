# Egypt Forge preview findings

## Archive index

A read-only Forge v28 index was generated from the user's locally owned `DataPC_ACE_Egypt.forge` archive.

- Archive size: 7,287,209,984 bytes
- Indexed entries: 77,823
- Parser-reported chunk layout: one chunk
- Index schema: `siwadroid.origins-forge-index.v1`

## Selected resource previews

All five previews were produced by `forge_resource_inspect.py`. No payload was decoded, decompressed, decrypted, or modified.

| Entry | Name | Stored bytes | Bytes previewed |
|---:|---|---:|---:|
| 357 | `EGY_RUI_Block_Stone_02A_LOD3` | 2,757 | 2,757 |
| 5392 | `EGY_RUI_Block_Stone_02A` | 3,091 | 3,091 |
| 5455 | `EGY_RUI_Block_Stone_02A_LOD2` | 14,424 | 4,096 |
| 42231 | `EGY_RUI_Block_Stone_02A_LOD1` | 24,117 | 4,096 |
| 35303 | `EGY_RUI_Block_Stone_02A_LOD0` | 35,655 | 4,096 |

The four suffixed records share an object-name stem and LOD suffix pattern, so they are plausible LOD variants. This naming pattern alone does not prove that they are directly renderable or that all dependencies are present.

## Entry 5392: Havok candidate

Entry 5392 is 3,091 bytes and was previewed in full. Readable markers occur at these resource-relative offsets:

| Marker | Offset |
|---|---:|
| `TAG0` | 150 |
| `SDKV` | 156 |
| `DATA` | 171 |
| `TYPE` | 591 |
| `TPTR` | 599 |
| `TSTR` | 615 |
| `ITEM` | 892 |
| `THSH` | 1,893 |
| `INDX` | 1,929 |
| `PTCH` | 1,949 |

Readable class strings include `hknpExternMeshShapeData`, `hkReferencedObject`, `hkcdStaticTree::Default6imd`, `hkArray`, `hkVector4`, and `hkHashMap`.

This is strong evidence for embedded Havok chunked serialization and an external-mesh/static-tree shape representation. It is a collision/physics-data candidate, not a confirmed visible render mesh. The literal SDKV payload contains `2160200`; its exact version interpretation has not been verified against this archive.

Public format reference: https://reshax.com/topic/198-havok-middleware/

The independent `havok_formats` reader documents TAG0 support for SDK versions 2015.1, 2016.2 and 2018.1, plus readers for external triangle meshes and `hknp` compressed meshes: https://docs.rs/havok-formats/latest/havok_formats/

That reader documents testing against Sekiro and Elden Ring, not Origins. It is a research lead only and is not a SiwaDroid dependency.

## Other selected previews

Entry 357 was read in full and includes the readable string `EgyptUnclassified_Atlas`, but no supported standard signature was identified. LOD2, LOD1 and LOD0 previews begin with the observed custom prefix `33 aa fb 57 99 fa 04 10`; the current inspector did not identify a supported exact signature. Their geometry encoding, vertex/index layout, compression and material dependencies remain unknown.

## Conclusion and next work

1. Probe entry 5392 as a bounded embedded Havok candidate. Do not assume it is suitable for visible rendering.
2. Continue format identification on the four LOD resources. These are the stronger candidates for a visible object, but no geometry has been decoded yet.
3. Keep collision and render geometry as separate paths. Collision data may be simplified and may lack UVs and materials.

Do not claim an Origins asset has been decoded or rendered until a parser produces validated geometry and the native Vulkan renderer displays it.

## Repository hygiene

- Use files from a legally obtained installation.
- Never commit game archives, executables, extracted models/textures/audio, proprietary keys, account data or authentication material.
- Keep generated inventory reports local; paths and filenames may be sensitive.
- Do not bypass DRM, account checks or ownership verification.
- Do not copy third-party source unless the exact source version and its licence permit that reuse.
