# Offline Oodle block decoding

decode_oodle_resource.py is an offline conversion helper. It is **not** linked
into the native Android game runtime and does not edit or repackage the original
Forge archive. It accepts either one already-extracted indexed resource or the
existing siwadroid-origins-lod-full-payload-probe JSON report.

The script validates the observed 31-byte v2 resource-block headers and bounds.
Raw-candidate blocks are copied. Recognized Oodle streams are passed to a
separately built ooz command-line decoder; decoded output must match the
block's declared size and is capped by --max-output.

## Build the separate decoder on Termux

~~~sh
pkg install -y git cmake clang make
mkdir -p "$HOME/siwadroid-tools"
cd "$HOME/siwadroid-tools"
git clone --recurse-submodules https://github.com/oMaN-Rod/ooz.git
cd ooz
git checkout b938f47dd2e7ade6a503993ab30e0cde734bbd47
git submodule update --init --recursive
cmake -S . -B build \
  -DOOZ_BUILD_BUN=OFF \
  -DOOZ_BUILD_EXE=ON \
  -DOOZ_BUILD_VALIDATE=OFF
cmake --build build --parallel 2
~~~

The external ooz project is GPL-3.0-or-later and warns that its parser is
not fuzz-safe. Treat it as an isolated offline converter; do not bundle it into
the native APK or feed it untrusted files. Review its licence and source before
building or distributing it.

## Decode the four previously collected LOD resources

The full probe report already stores the exact resource bytes as hex, so no
additional resource upload is needed:

~~~sh
python tools/origins_asset_recon/decode_oodle_resource.py \
  --probe-json /storage/emulated/0/Download/siwadroid-egypt-lod-full-probe.json \
  --name EGY_RUI_Block_Stone_02A_LOD0 \
  --ooz "$HOME/siwadroid-tools/ooz/build/ooz" \
  --output-dir "$HOME/siwadroid-decoded/stone-02a-lod0"
~~~

Repeat with LOD1, LOD2 and LOD3. The converter writes stored and decoded
blocks separately, plus a JSON report. It deliberately does not interpret
the decoded bytes as vertices: mesh layout, indices, materials, coordinates
and dependency semantics must still be validated independently.

## Tests

~~~sh
python -m unittest discover \
  -s tools/origins_asset_recon/tests -p 'test_decode_oodle_resource.py' -v
~~~
