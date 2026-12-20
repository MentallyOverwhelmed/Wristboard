#!/usr/bin/env bash
# Build Wristboard: host tests, cross-compile the core + Tizen shells for ARM,
# and package a signed TPK containing the IME and Wristboard Lab.
set -euo pipefail

cd "$(dirname "$0")/.."

# Locate a Tizen 4.0 wearable SDK (the full SDK bundles the cross toolchains).
if [ -z "${TIZEN_SDK:-}" ]; then
  for cand in "$HOME/tools/tizen-sdk-full" "$HOME/tools/tizen-sdk"; do
    if [ -x "$cand/tools/arm-linux-gnueabi-gcc-9.2/bin/arm-linux-gnueabi-g++" ] &&
       [ -x "$cand/tools/ide/bin/tizen" ]; then
      TIZEN_SDK="$cand"
      break
    fi
  done
fi
TIZEN_SDK="${TIZEN_SDK:-$HOME/tools/tizen-sdk-full}"
TIZEN_PROFILE="${TIZEN_PROFILE:-wristrix-tizen}"
ROOTSTRAP="$TIZEN_SDK/platforms/tizen-4.0/wearable/rootstraps/wearable-4.0-device.core"
GCC9="$TIZEN_SDK/tools/arm-linux-gnueabi-gcc-9.2/bin/arm-linux-gnueabi-g++"
GCC6="$TIZEN_SDK/tools/arm-linux-gnueabi-gcc-6.2/bin/arm-linux-gnueabi-g++"
TIZEN_CLI="$TIZEN_SDK/tools/ide/bin/tizen"
LIBSTDCPP6="$TIZEN_SDK/tools/arm-linux-gnueabi-gcc-6.2/arm-tizen-linux-gnueabi/lib"

for tool in "$GCC9" "$GCC6" "$TIZEN_CLI"; do
  if [ ! -x "$tool" ]; then
    echo "error: Tizen SDK tool not found: $tool" >&2
    echo "Set TIZEN_SDK to a Tizen 4.0 wearable SDK (full SDK with toolchains)." >&2
    exit 1
  fi
done
if [ ! -d "$ROOTSTRAP/usr/include" ]; then
  echo "error: rootstrap not found: $ROOTSTRAP" >&2
  exit 1
fi

# Host tests first.
scripts/test.sh

export PKG_CONFIG_SYSROOT_DIR="$ROOTSTRAP"
export PKG_CONFIG_LIBDIR="$ROOTSTRAP/usr/lib/pkgconfig:$ROOTSTRAP/usr/share/pkgconfig"

BUILD=tizen-app/build
OBJ="$BUILD/obj"
STAGE="$BUILD/project"

rm -rf "$STAGE" "$OBJ"
mkdir -p "$OBJ/core" "$OBJ/ui" "$STAGE/bin" "$STAGE/shared/res" "$STAGE/res"

CXXFLAGS=(--sysroot="$ROOTSTRAP" -std=c++17 -O2 -fPIC -pthread -Wno-attributes)
for dir in "$ROOTSTRAP"/usr/include/*-1 "$ROOTSTRAP"/usr/include/eina-1/eina \
  "$ROOTSTRAP"/usr/include/appfw "$ROOTSTRAP"/usr/include/system \
  "$ROOTSTRAP"/usr/include/ui "$ROOTSTRAP"/usr/include/dlog \
  "$ROOTSTRAP"/usr/include/cairo "$ROOTSTRAP"/usr/include/device \
  "$ROOTSTRAP"/usr/include/freetype2; do
  if [ -d "$dir" ]; then
    CXXFLAGS+=(-I"$dir")
  fi
done
CXXFLAGS+=(-I"$ROOTSTRAP/usr/include" -Icore/include -Itizen-app/inc)

# Compile core sources (portable, no Tizen headers).
CORE_OBJS=()
while IFS= read -r -d '' src; do
  rel="${src#core/src/}"
  o="$OBJ/core/$(echo "$rel" | tr / _).o"
  echo "  CC $src"
  "$GCC9" "${CXXFLAGS[@]}" -c "$src" -o "$o"
  CORE_OBJS+=("$o")
done < <(find core/src -type f -name '*.cpp' -print0 | sort -z)

if [ "${#CORE_OBJS[@]}" -eq 0 ]; then
  echo "error: no core sources found under core/src" >&2
  exit 1
fi

# Compile shared shell helper.
SHELL_OBJS=()
for src in tizen-app/src/wb_shell.cpp; do
  o="$OBJ/ui/$(basename "${src%.cpp}").o"
  echo "  CC $src"
  "$GCC9" "${CXXFLAGS[@]}" -c "$src" -o "$o"
  SHELL_OBJS+=("$o")
done

compile_shell() {
  local src="$1"
  local o="$OBJ/ui/$(basename "${src%.cpp}").o"
  echo "  CC $src" >&2
  "$GCC9" "${CXXFLAGS[@]}" -c "$src" -o "$o"
}

compile_shell tizen-app/src/ime_main.cpp
compile_shell tizen-app/src/lab_main.cpp
IME_OBJ="$OBJ/ui/ime_main.o"
LAB_OBJ="$OBJ/ui/lab_main.o"

LINK_LIBS="-lelementary -lecore -levas -lappcore-agent -lcapi-appfw-application -lcapi-appfw-app-common -lcapi-ui-inputmethod -lcapi-ui-inputmethod-manager -lcapi-system-device -lcairo -lfreetype -ldlog -ldl -lpthread -lm"

link_bin() {
  local out="$1"; shift
  "$GCC6" --sysroot="$ROOTSTRAP" -o "$out" "$@" \
    -L"$ROOTSTRAP/usr/lib" -L"$LIBSTDCPP6" \
    -Wl,-rpath,'$ORIGIN/../lib' \
    -Wl,-rpath-link,"$ROOTSTRAP/usr/lib" -Wl,-rpath-link,"$LIBSTDCPP6" \
    $LINK_LIBS
}

echo "==> Linking wristboard-ime"
link_bin "$STAGE/bin/wristboard-ime" "${CORE_OBJS[@]}" "${SHELL_OBJS[@]}" "$IME_OBJ"
echo "==> Linking wristboard-lab"
link_bin "$STAGE/bin/wristboard-lab" "${CORE_OBJS[@]}" "${SHELL_OBJS[@]}" "$LAB_OBJ"

echo "==> Staging TPK project"
STRIP6="$TIZEN_SDK/tools/arm-linux-gnueabi-gcc-6.2/bin/arm-linux-gnueabi-strip"
if [ -x "$STRIP6" ]; then
  "$STRIP6" --strip-unneeded "$STAGE/bin/wristboard-ime" "$STAGE/bin/wristboard-lab"
fi
chmod 0755 "$STAGE/bin/wristboard-ime" "$STAGE/bin/wristboard-lab"
install -m 0644 tizen-app/tizen-manifest.xml "$STAGE/"
install -m 0644 tizen-app/project_def.prop "$STAGE/"
cp -R tizen-app/shared/. "$STAGE/shared/"
cp -R tizen-app/res/. "$STAGE/res/"

cat > "$STAGE/build.info" <<EOF
project-path=$PWD/$STAGE
profile=wearable-4.0
profile-version=4.0
architecture=arm
toolchain=gcc-9.2
config=Release
type=app
EOF

# The CLI resolves relative project/working paths against its own install
# directory, so hand it absolute paths.
SDK_INSTALLED="$(sed -n 's/^TIZEN_SDK_INSTALLED_PATH=//p' "$TIZEN_SDK/sdk.info" 2>/dev/null || true)"
if [ -n "$SDK_INSTALLED" ] && [ ! -d "$SDK_INSTALLED" ]; then
  echo "warning: $TIZEN_SDK/sdk.info points to missing '$SDK_INSTALLED';" >&2
  echo "         tizen package expects that path to exist (e.g. a symlink to $TIZEN_SDK)." >&2
fi

STAGE_ABS="$PWD/$STAGE"
OUT_ABS="$PWD/$BUILD"
echo "==> Packaging and signing with profile '$TIZEN_PROFILE'"
PATH="$TIZEN_SDK/tools/ide/bin:$TIZEN_SDK/tools:$PATH" \
  "$TIZEN_CLI" package -t tpk -s "$TIZEN_PROFILE" -p "$STAGE_ABS" -o "$OUT_ABS" -- "$STAGE_ABS/bin"

shopt -s nullglob
tpks=("$STAGE"/bin/*.tpk)
if [ "${#tpks[@]}" -eq 0 ]; then
  echo "error: tizen package did not produce a TPK" >&2
  exit 1
fi
latest="${tpks[0]}"
for candidate in "${tpks[@]}"; do
  if [ "$candidate" -nt "$latest" ]; then
    latest="$candidate"
  fi
done
cp "$latest" "$BUILD/"
rm -f "$STAGE"/bin/*.tpk
echo "Built $BUILD/$(basename "$latest")"
