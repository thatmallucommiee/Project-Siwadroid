#!/data/data/com.termux/files/usr/bin/bash
set -Eeuo pipefail

REPO_URL="https://github.com/thatmallucommiee/Project-Siwadroid.git"
REPO_BRANCH="origins-asset-decoder"
OOZ_URL="https://github.com/oMaN-Rod/ooz.git"
OOZ_COMMIT="b938f47dd2e7ade6a503993ab30e0cde734bbd47"
DL="/storage/emulated/0/Download"
REPO_DIR="$HOME/siwadroid-asset-decoder-src"
OOZ_DIR="$HOME/siwadroid-tools/ooz"
OUTPUT="$HOME/siwadroid-egypt-lod-decoded"
PROBE="$DL/siwadroid-egypt-lod-full-probe.json"

if [ ! -d "$DL" ]; then
  termux-setup-storage
fi
mkdir -p "$HOME/siwadroid-tools"

for command in git cmake clang make python zip; do
  if ! command -v "$command" >/dev/null 2>&1; then
    echo "Installing missing build tool: $command"
    pkg install -y "$command"
  fi
done

if [ ! -f "$PROBE" ]; then
  echo "Missing probe file: $PROBE"
  echo "Copy siwadroid-egypt-lod-full-probe.json into your Download folder and retry."
  exit 1
fi

if [ ! -d "$REPO_DIR/.git" ]; then
  git clone --depth 1 --branch "$REPO_BRANCH" "$REPO_URL" "$REPO_DIR"
else
  REMOTE="$(git -C "$REPO_DIR" remote get-url origin 2>/dev/null || true)"
  if [ "$REMOTE" != "$REPO_URL" ]; then
    echo "Refusing to reuse $REPO_DIR because its Git remote is different."
    exit 1
  fi
  git -C "$REPO_DIR" fetch origin "$REPO_BRANCH"
  git -C "$REPO_DIR" checkout "$REPO_BRANCH"
  git -C "$REPO_DIR" pull --ff-only origin "$REPO_BRANCH"
fi

if [ ! -d "$OOZ_DIR/.git" ]; then
  git clone --recurse-submodules "$OOZ_URL" "$OOZ_DIR"
else
  REMOTE="$(git -C "$OOZ_DIR" remote get-url origin 2>/dev/null || true)"
  if [ "$REMOTE" != "$OOZ_URL" ]; then
    echo "Refusing to reuse $OOZ_DIR because its Git remote is different."
    exit 1
  fi
fi

git -C "$OOZ_DIR" checkout "$OOZ_COMMIT"
git -C "$OOZ_DIR" submodule update --init --recursive

cmake -S "$OOZ_DIR" -B "$OOZ_DIR/build" \
  -DCMAKE_BUILD_TYPE=Release \
  -DOOZ_BUILD_BUN=OFF \
  -DOOZ_BUILD_EXE=ON \
  -DOOZ_BUILD_VALIDATE=OFF
cmake --build "$OOZ_DIR/build" --parallel 2

OOZ="$OOZ_DIR/build/ooz"
if [ ! -x "$OOZ" ]; then
  echo "Ooz CLI was not produced at $OOZ"
  exit 1
fi

DECODER="$REPO_DIR/tools/origins_asset_recon/decode_oodle_resource.py"
mkdir -p "$OUTPUT"
for lod in 0 1 2 3; do
  name="EGY_RUI_Block_Stone_02A_LOD\${lod}"
  target="$OUTPUT/LOD\${lod}"
  echo "=== Decoding $name ==="
  python "$DECODER" \
    --probe-json "$PROBE" \
    --name "$name" \
    --ooz "$OOZ" \
    --output-dir "$target"
done

ARCHIVE="$DL/SIWADROID_DECODED_LOD_SET.zip"
rm -f "$ARCHIVE"
cd "$HOME"
zip -qr "$ARCHIVE" "$(basename "$OUTPUT")"
echo
echo "LOD decoding completed. Output archive: $ARCHIVE"
ls -lh "$ARCHIVE"
