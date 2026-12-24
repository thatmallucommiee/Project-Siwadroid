# Origins resource container v2 — current evidence

## Four user-owned Egypt LOD samples

The local `DataPC_ACE_Egypt.forge` index identifies four `EGY_RUI_Block_Stone_02A` resources:

| Resource | Entry | Stored bytes | First raw block | Second block: decoded / stored |
|---|---:|---:|---:|---:|
| LOD0 | 35303 | 35,655 | 44 / 44 | 54,927 / 35,549 |
| LOD1 | 42231 | 24,117 | 44 / 44 | 35,827 / 24,011 |
| LOD2 | 5455 | 14,424 | 44 / 44 | 21,107 / 14,318 |
| LOD3 | 357 | 2,757 | 30 / 30 | 3,832 / 2,665 |

All begin with `33 aa fb 57 99 fa 04 10`, version u16=2, codec-type byte `0x08`. Each resource contains two contiguous wrapper records. The first record has one raw-size-equals-stored-size block and terminates exactly at offset 75 (LOD0–LOD2) or 61 (LOD3). The second begins there and its declared stored block ends exactly at end-of-resource.

The observed v2 header is 8-byte marker, u16 version, u8 type, two u16 fields, then a u32 chunk count. Each 8-byte chunk-table row in these samples has the form `[raw byte][u24 LE decoded size][raw byte][u24 LE stored size]`. The two prefix bytes are preserved without assigning them semantics. Each stored block is preceded by four bytes recorded as a raw CRC-like field; the parser does not validate those four bytes.

## Codec hint

The public QuickBMS `assassin_creed_raw.bms` v0.1.4 mapping lists codec type 8 as Oodle (also lists types 4 and 7 as Oodle, 3 as Zstandard, 0/1 as LZO1X, 2 as LZO2A, 5 as LZO1C). All four LOD samples have type byte 8. This is a strong format reference, not a successful decode by SiwaDroid. The historical discussion also records uncertainty over multiple headers and chunk-count sizing.

References:
- Script mirror: https://github.com/anderlli0053/quickbms_scripts/blob/Main/1/assassin_creed_raw.bms
- QuickBMS script catalogue: https://aluigi.altervista.org/quickbms_list.php
- Historical Origins format discussion: https://zenhax.com/viewtopic.php@t=7901.html

## Android decompression blocker

The user's installation inventory lists `oo2core_4_win64.dll` (883,712 bytes). This is a Windows x64 game dependency, not a native Android ARM64 library, and cannot simply be linked into the Android runtime. A lawful Android-compatible Oodle decoder and the right to distribute it are required. The parser only reports the Oodle hint; it does not load this DLL or any decompressor.

## Still unknown

No compressed block has been decoded, no checksum validated, and no mesh vertex/index format, coordinate system, texture reference or material binding has been established. The meanings of the two header u16 fields and of each chunk table's prefix bytes are also unknown. The next gates are permitted ARM64 decompression, exact output-size verification, decoded fixture hashes, then clean-room geometry interpretation and on-device rendering.

No game assets or payloads are stored in this repository.

## Native parser

`native/assets/origins_v2_container.h/.cpp` parses the observed v2 wrapper chain into bounded chunk metadata and offsets into the original input buffer. The chunk table parser uses the 24-bit size fields measured in the user-owned LOD samples; the opaque prefix bytes are retained. It never invokes Oodle or any other codec. CI includes synthetic wire-layout regression cases matching the observed LOD0 and LOD3 sizes and wrapper boundaries.
