# Offline Oodle block decoding

decode_oodle_resource.py is an offline conversion helper. It is **not** linked
into the native Android game runtime and does not edit or repackage the original
Forge archive. It accepts either one already-extracted indexed resource or the
existing full-payload LOD probe JSON report.

The parser validates the observed 31-byte v2 block headers and bounds. Blocks
whose stored and declared decoded sizes match are copied as raw candidates;
that equality alone is not proof of their internal format. Recognized Oodle
blocks are passed to a separately built ooz CLI. The wrapper adds the 8-byte
little-endian uncompressed-size prefix required by the Ooz command-line input
format, then verifies that output length exactly matches the declared block
size. Output is capped by --max-output.

## Run on Termux

Copy siwadroid-egypt-lod-full-probe.json into Android's Download folder,
then run the complete script from Termux:

~~~sh
bash tools/origins_asset_recon/decode_egypt_lods_termux.sh
~~~

The script:

1. Updates and upgrades Termux packages to repair partially upgraded native
   libraries, then installs the required build tools.
2. Checks that CMake and clang++ actually launch and that a C++ executable
   links and runs. If CMake still fails to launch, it reinstalls libc++,
   cmake and clang.
3. Reuses the existing Ooz checkout when its Git remote matches, checks out the
   pinned Ooz revision, and updates its submodules.
4. Builds Ooz as an isolated Termux command-line tool.
5. Decodes the four named Egypt LOD resources from the JSON probe, checks that
   each one contains at least one successfully decoded Oodle block, and only
   then creates SIWADROID_DECODED_LOD_SET.zip in Android's Download folder.

The package upgrade can download and install updates for the Termux environment.
It does not delete the game installation or the existing Ooz source directory.
If the package manager cannot repair the C++ runtime mismatch, the script stops
and prints the failing command instead of reporting a successful decode.

## Manual decode

~~~sh
python tools/origins_asset_recon/decode_oodle_resource.py \
  --probe-json /storage/emulated/0/Download/siwadroid-egypt-lod-full-probe.json \
  --name EGY_RUI_Block_Stone_02A_LOD0 \
  --ooz "$HOME/siwadroid-tools/ooz/build/ooz" \
  --output-dir "$HOME/siwadroid-decoded/stone-02a-lod0"
~~~

The converter writes each stored block, each decoded block, and a
resource-report.json. It deliberately does not interpret decoded bytes as
vertices: mesh layout, indices, materials, coordinate systems and dependency
semantics still require independent validation.

## Decoder provenance and safety

The external Ooz project is GPL-3.0-or-later and warns that its parser is not
fuzz-safe. Treat it as an isolated offline converter; do not bundle it into the
native APK or feed it untrusted files. Review its licence and source before
building or distributing it.

## Tests

~~~sh
python -m unittest discover \
  -s tools/origins_asset_recon/tests -p 'test_decode_oodle_resource.py' -v
~~~

The unit tests use synthetic resources and a fake Ooz executable. They validate
the 8-byte size prefix, output-size enforcement, parser bounds and error
handling. They do not prove that any Assassin's Creed Origins payload can be
decoded successfully.
