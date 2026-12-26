# Origins asset export recovery status — 2026-12-26

## Scope

This report records the Colab/Google Drive export diagnostics supplied during the Track B investigation. It does not contain Ubisoft game assets or claim that the exports are valid ZIP archives.

## Existing Track B tooling

The `track-b-fuzzy-native-runtime` branch already contains the original project tooling, including:

- `tools/origins_asset_recon/decode_forge_v28_v2.py`
- `tools/origins_asset_recon/oodle_host/`
- `tools/origins_asset_recon/tests/test_decode_forge_v28_v2.py`
- `tools/colab/SiwaDroid_Origins_OneCell.ipynb`
- `.github/workflows/native-prototype.yml`

These files were already present in the branch tree at the time of this report; this report does not re-upload duplicate copies.

## Colab export inventory

The following files were found under `MyDrive/SiwaDroid/OriginsAssetPipeline`:

| Export folder | ZIP size (bytes) | External manifest |
|---|---:|---|
| `20261225T230450Z` | 4,867,258,579 | Present, 17,283,653 bytes |
| `20261225T231350Z` | 3,391,430,656 | Present, 15,218,533 bytes |
| `20261225T232117Z` | 7,841,279,217 | Not found |
| `20261226T003150Z` | 4,279,865,986 | Not found |
| `20261226T015649Z` | 3,473,794,108 | Present, 15,829,415 bytes |

The diagnostic did not successfully open the `20261226T015649Z` archive with Python's ZIP reader. Its first bytes were `PK 03 04`, a local-file ZIP header, but Python raised `BadZipFile: File is not a zip file`. This is consistent with a missing or damaged ZIP central directory, but the exact cause has not yet been proven.

The external manifest exists as a sibling file named `origins-decoded-v2-assets.zip.manifest.jsonl`; the earlier Havok probe's assumption that the manifest was embedded inside the ZIP was incorrect.

The five archives have not all been validated. Do not assume an older export is valid until it passes ZIP directory and integrity checks.

## Prior decode summary (separate earlier export)

The earlier `20261226T003150Z` run report recorded:

- 11 archives seen; 9 indexed.
- 49,061 indexed entries.
- 45,115 v2 candidates.
- 41,432 resources exported.
- 4,252,583,942 decoded bytes (3.961 GiB).
- 35,193 Oodle chunks decoded and 58,939 raw chunks copied.
- 3,682 candidates skipped because a non-Mermaid chunk had unequal stored/decoded sizes and its codec was not guessed.
- 2 archives unsupported or failed.
- Export stopped at the configured 4 GiB budget.

These are exporter-reported counts, not an independent validation that every exported resource is semantically decoded or usable.

## Havok investigation status

A decoded resource named `DataBlock_CYR_Ev1_Boss_RH_Body` was reported to contain 12 `TAG0` signatures, `SDKV20160200` strings, Havok `hknp` collision-shape class names, and skeleton references. This is evidence of embedded Havok-related data, not proof that a character render mesh has been extracted or parsed.

The candidate Tagfile boundaries and parser compatibility remain unverified. The previous extraction approach used offsets between adjacent `TAG0` signatures as a heuristic; it must not be treated as a validated Tagfile boundary algorithm.

## Next actions

1. Re-mount Google Drive in the active Colab runtime.
2. Test all five existing ZIP files for a readable central directory and run an integrity test where possible.
3. Preserve all originals; attempt recovery only to a separate output file.
4. Read the external JSONL manifest as a sibling file, not as a ZIP member.
5. Validate exact Tagfile section boundaries before attempting Havok parsing.
6. Do not describe collision data, an asset viewer, or a renderer smoke test as playable Origins gameplay.

## Data handling

The multi-gigabyte decoded game-asset archives are not included in this repository commit. They remain in the user's Google Drive. This commit contains only project documentation and does not redistribute Ubisoft game files.
