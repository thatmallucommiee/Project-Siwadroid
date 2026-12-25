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
ARCHIVE="$DL/SIWADROID_DECODED_LOD_SET.zip"

fail() {
  printf '\nERROR: %s\n' "$*" >&2
  exit 1
}

on_error() {
  status=$?
  printf '\nERROR: command failed at line %s (exit %s).\n' "$1" "$status" >&2
  printf 'No success archive will be reported unless all four LOD resources decode.\n' >&2
  exit "$status"
}
trap 'on_error "$LINENO"' ERR

command -v pkg >/dev/null 2>&1 || fail "This script must be run inside Termux."

printf '%s\n' "=== SiwaDroid Egypt LOD decoder ==="
printf '%s\n' "This updates Termux packages to repair the previously reported C++ runtime mismatch."
printf '%s\n' "It does not delete the game folder or the existing Ooz source checkout."

# Repair the partially upgraded Termux environment before invoking CMake.
pkg update
pkg upgrade -y
pkg install -y git cmake clang make python zip

# Reinstall the runtime/toolchain packages if CMake or the C++ compiler still fails.
if ! cmake --version >/dev/null 2>&1 || ! clang++ --version >/dev/null 2>&1; then
  printf '%s\n' "CMake/compiler check failed after package upgrade; reinstalling the Termux C++ toolchain."
  pkg reinstall -y libc++ cmake clang
fi

cmake --version >/dev/null 2>&1 || fail "CMake still cannot start. Check Termux package sources and the libc++ installation."
clang++ --version >/dev/null 2>&1 || fail "clang++ still cannot start after reinstalling libc++/clang."

TOOLCHAIN_TEST="$HOME/.siwadroid-cxx-link-test"
printf '%s\n' '#include <iostream>' 'int main(){std::cout << "ok\n";}' |
  clang++ -x c++ - -o "$TOOLCHAIN_TEST"
"$TOOLCHAIN_TEST" | grep -qx "ok"
rm -f "$TOOLCHAIN_TEST"

if [ ! -r "$DL" ]; then
  termux-setup-storage
fi
[ -r "$DL" ] || fail "Android shared-storage permission is unavailable. Run termux-setup-storage and allow access."
[ -f "$PROBE" ] || fail "Missing $PROBE. Copy siwadroid-egypt-lod-full-probe.json into the Android Download folder."

# Validate the exact four probe records before downloading/building anything else.
python - "$PROBE" <<'PY'
import json
import sys
from pathlib import Path

path = Path(sys.argv[1])
try:
    report = json.loads(path.read_text(encoding="utf-8"))
except Exception as exc:
    raise SystemExit(f"Invalid probe JSON: {exc}")

resources = report.get("resources")
if not isinstance(resources, list):
    raise SystemExit("Probe JSON is missing its resources array.")

for lod in range(4):
    name = f"EGY_RUI_Block_Stone_02A_LOD{lod}"
    matches = [item for item in resources
               if isinstance(item, dict) and item.get("name") == name]
    if len(matches) != 1:
        raise SystemExit(
            f"Expected exactly one {name} record; found {len(matches)}."
        )
    item = matches[0]
    payload = item.get("full_payload_hex")
    if not isinstance(payload, str) or not payload:
        raise SystemExit(f"{name} is missing full_payload_hex.")
    try:
        byte_count = len(bytes.fromhex(payload))
    except ValueError as exc:
        raise SystemExit(f"{name} has invalid hex payload: {exc}")
    if item.get("stored_size") != byte_count or item.get("bytes_read") != byte_count:
        raise SystemExit(
            f"{name} size mismatch: decoded hex={byte_count}, "
            f"stored_size={item.get('stored_size')}, bytes_read={item.get('bytes_read')}."
        )
print("Probe validation passed: all four LOD payloads are present and size-consistent.")
PY

mkdir -p "$HOME/siwadroid-tools"

# Refresh the isolated decoder-helper checkout.
if [ -d "$REPO_DIR/.git" ]; then
  remote="$(git -C "$REPO_DIR" remote get-url origin 2>/dev/null || true)"
  [ "$remote" = "$REPO_URL" ] || fail "Refusing to reuse $REPO_DIR: its Git remote is not the SiwaDroid repository."
  git -C "$REPO_DIR" fetch origin "$REPO_BRANCH"
  git -C "$REPO_DIR" checkout "$REPO_BRANCH"
  git -C "$REPO_DIR" pull --ff-only origin "$REPO_BRANCH"
elif [ -e "$REPO_DIR" ]; then
  fail "$REPO_DIR exists but is not a Git checkout. Move it aside manually; this script will not delete it."
else
  git clone --depth 1 --branch "$REPO_BRANCH" "$REPO_URL" "$REPO_DIR"
fi

# Reuse the user's existing Ooz checkout; only fetch the pinned source revision.
if [ -d "$OOZ_DIR/.git" ]; then
  remote="$(git -C "$OOZ_DIR" remote get-url origin 2>/dev/null || true)"
  [ "$remote" = "$OOZ_URL" ] || fail "Refusing to reuse $OOZ_DIR: its Git remote is not the expected Ooz repository."
elif [ -e "$OOZ_DIR" ]; then
  fail "$OOZ_DIR exists but is not a Git checkout. Move it aside manually; this script will not delete it."
else
  git clone --recurse-submodules "$OOZ_URL" "$OOZ_DIR"
fi

git -C "$OOZ_DIR" fetch origin "$OOZ_COMMIT"
git -C "$OOZ_DIR" checkout --detach "$OOZ_COMMIT"
git -C "$OOZ_DIR" submodule update --init --recursive

# Apply the small libc++ portability fix required by Android/Termux.
# Upstream uses std::basic_string<uint8>, but libc++ has no char_traits<uint8>.
python - "$OOZ_DIR/compr_multiarray.cpp" <<'PY'
import sys
from pathlib import Path

path = Path(sys.argv[1])
source = path.read_text(encoding="utf-8")
old_decl = "  std::basic_string<uint8> tempstring;"
new_decl = "  std::vector<uint8> tempstring;"
old_append = "          tempstring.append(array_data[j] + pear.char_idx, pear.char_count);"
new_append = ("          tempstring.insert(tempstring.end(), array_data[j] + pear.char_idx, "
              "array_data[j] + pear.char_idx + pear.char_count);")

if old_decl in source:
    if source.count(old_decl) != 1 or source.count(old_append) != 1:
        raise SystemExit("Unexpected upstream Ooz source layout; refusing an unsafe portability patch.")
    source = source.replace(old_decl, new_decl).replace(old_append, new_append)
elif new_decl in source and new_append in source:
    print("Ooz libc++ portability patch already present.")
else:
    raise SystemExit("Ooz portability patch did not match the pinned source; refusing to build.")
path.write_text(source, encoding="utf-8")
print("Applied Ooz byte-buffer portability patch for libc++.")
PY

DECODER="$REPO_DIR/tools/origins_asset_recon/decode_oodle_resource.py"
[ -f "$DECODER" ] || fail "Decoder source is missing from the checked-out repository: $DECODER"

printf '%s\n' "=== Configure and build the isolated Ooz command-line decoder ==="
cmake -S "$OOZ_DIR" -B "$OOZ_DIR/build" \
  -DCMAKE_BUILD_TYPE=Release \
  -DOOZ_BUILD_BUN=OFF \
  -DOOZ_BUILD_EXE=ON \
  -DOOZ_BUILD_VALIDATE=OFF
cmake --build "$OOZ_DIR/build" --parallel 2

OOZ="$OOZ_DIR/build/ooz"
[ -x "$OOZ" ] || fail "Ooz build completed without producing the executable at $OOZ"

mkdir -p "$OUTPUT"
decoded_total=0

for lod in 0 1 2 3; do
  name="EGY_RUI_Block_Stone_02A_LOD${lod}"
  target="$OUTPUT/LOD$lod"

  printf '\n=== Decode %s ===\n' "$name"
  rm -rf "$target"
  mkdir -p "$target"

  python "$DECODER" \
    --probe-json "$PROBE" \
    --name "$name" \
    --ooz "$OOZ" \
    --output-dir "$target"

  report="$target/resource-report.json"
  [ -s "$report" ] || fail "$name did not produce a resource report."

  count="$(python - "$report" <<'PY'
import json
import sys
from pathlib import Path

report = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
blocks = report.get("blocks", [])
count = sum(1 for item in blocks if item.get("status") == "decoded-by-ooz")
if count < 1:
    statuses = ", ".join(
        f"block {item.get('index')}: {item.get('status')}"
        for item in blocks
    ) or "no blocks found"
    raise SystemExit(f"No Oodle block decoded successfully ({statuses}).")
print(count)
PY
)"
  decoded_total=$((decoded_total + count))
  printf 'Oodle blocks decoded for LOD%s: %s\n' "$lod" "$count"
done

[ "$decoded_total" -ge 4 ] || fail "Expected at least one successful Oodle decode for each LOD; got $decoded_total total."

rm -f "$ARCHIVE"
cd "$HOME"
zip -qr "$ARCHIVE" "$(basename "$OUTPUT")"
[ -s "$ARCHIVE" ] || fail "Decoded output archive was not created."

printf '\n%s\n' "=== COMPLETED ==="
printf 'Successfully decoded Oodle blocks: %s\n' "$decoded_total"
printf 'Decoded output folder: %s\n' "$OUTPUT"
printf 'Archive: %s\n' "$ARCHIVE"
ls -lh "$ARCHIVE"
