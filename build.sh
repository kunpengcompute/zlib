#!/bin/sh

set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BASELINE_TAR="$ROOT_DIR/zlib-1.2.12.tar.gz"
PATCH_FILE="$ROOT_DIR/zlib-optimizs-v1.2.12.patch"
TMP_ROOT="${TMP_ROOT:-$ROOT_DIR/tmp}"
RUN_TESTS="${RUN_TESTS:-1}"
RUN_INSTALL="${RUN_INSTALL:-1}"

usage()
{
    cat <<'EOF'
Usage:
  ./build.sh [zlib configure options]

Examples:
  ./build.sh
  ./build.sh --sve
  JOBS=16 RUN_TESTS=1 RUN_INSTALL=1 ./build.sh
  BUILD_DIR=tmp/my-build INSTALL_PREFIX=/opt/zlib-1.2.12-opt ./build.sh

Environment:
  BUILD_DIR       Build directory. It must not already exist.
  INSTALL_PREFIX  Installation prefix. Default: <build-dir>/install
  JOBS            Parallel make jobs. Default: detected CPU count
  RUN_TESTS       Run "make test" when set to 1. Default: 1
  RUN_INSTALL     Run "make install" when set to 1. Default: 1
  TMP_ROOT        Intermediate-file root. Default: ./tmp

The optimized AArch64 NEON build is selected automatically by configure.
Use --sve only when both the compiler and target CPU support SVE.
EOF
}

if [ "${1:-}" = "-h" ] || [ "${1:-}" = "--help" ]; then
    usage
    exit 0
fi

for file in "$BASELINE_TAR" "$PATCH_FILE"; do
    if [ ! -f "$file" ]; then
        echo "Error: required file not found: $file" >&2
        exit 1
    fi
done

for command in tar make; do
    if ! command -v "$command" >/dev/null 2>&1; then
        echo "Error: required command not found: $command" >&2
        exit 1
    fi
done

if ! command -v git >/dev/null 2>&1 && ! command -v patch >/dev/null 2>&1; then
    echo "Error: either git or patch is required to apply the optimization." >&2
    exit 1
fi

mkdir -p "$TMP_ROOT"

if [ -n "${BUILD_DIR:-}" ]; then
    case "$BUILD_DIR" in
        /*) ;;
        *) BUILD_DIR="$ROOT_DIR/$BUILD_DIR" ;;
    esac
    if [ -e "$BUILD_DIR" ]; then
        echo "Error: BUILD_DIR already exists: $BUILD_DIR" >&2
        exit 1
    fi
    mkdir -p "$BUILD_DIR"
else
    BUILD_DIR=$(mktemp -d "$TMP_ROOT/zlib-build.XXXXXX")
fi

if [ -z "${JOBS:-}" ]; then
    if command -v nproc >/dev/null 2>&1; then
        JOBS=$(nproc)
    elif command -v getconf >/dev/null 2>&1; then
        JOBS=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)
    else
        JOBS=1
    fi
fi

INSTALL_PREFIX="${INSTALL_PREFIX:-$BUILD_DIR/install}"

echo "Extracting baseline to: $BUILD_DIR"
tar -xzf "$BASELINE_TAR" -C "$BUILD_DIR" --strip-components=1

cd "$BUILD_DIR"

echo "Applying optimization patch"
if command -v git >/dev/null 2>&1; then
    git apply --check --whitespace=nowarn "$PATCH_FILE"
    git apply --whitespace=nowarn "$PATCH_FILE"
else
    patch --dry-run -p1 < "$PATCH_FILE"
    patch -p1 < "$PATCH_FILE"
fi

case "$(uname -s)" in
    Linux) ;;
    *)
        echo "Warning: this optimization package is intended for Linux; the patched configure flags may not work here." >&2
        ;;
esac

case "$(uname -m)" in
    aarch64|arm64) ;;
    *)
        echo "Warning: this is not an AArch64 host; ARM NEON/SVE paths will not be enabled automatically." >&2
        ;;
esac

echo "Configuring with prefix: $INSTALL_PREFIX"
./configure --prefix="$INSTALL_PREFIX" "$@"

echo "Building with $JOBS job(s)"
make -j"$JOBS"

if [ "$RUN_TESTS" = "1" ]; then
    echo "Running zlib tests"
    make test
fi

if [ "$RUN_INSTALL" = "1" ]; then
    echo "Installing to: $INSTALL_PREFIX"
    make install
fi

echo
echo "Build completed."
echo "Patched source and build output: $BUILD_DIR"
if [ "$RUN_INSTALL" = "1" ]; then
    echo "Installed files: $INSTALL_PREFIX"
fi
