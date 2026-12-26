#!/usr/bin/env bash
# Build the default IPP application, run native tests and inspect the Debian package.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
host=$(dpkg --print-architecture)
target=${1:-$host}
case "$target" in
    amd64|arm64|armhf|i386|riscv64) ;;
    *) echo "Unsupported Debian architecture $target" >&2; exit 2 ;;
esac

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
build="$work/build"
artifacts=${SPLIX_ARTIFACTS:-"$PWD/artifacts"}
if [[ "$target" == "$host" ]]; then
    cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
else
    cmake --preset "ci-$target" -B "$build" -DBUILD_TESTING=OFF
fi
cmake --build "$build" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"

if [[ "$target" == "$host" ]]; then
    ctest --test-dir "$build" --output-on-failure --no-tests=error
else
    echo "Cross build for $target on $host. Runtime tests skipped."
fi

check_install() {
    local root=$1 legacy
    if [[ ! -x "$root/usr/bin/splix-printer-app" ]]; then
        echo "Missing installed IPP application in $root" >&2
        exit 1
    fi
    legacy=$(find "$root" \( -name rastertoqpdl -o -name pstoqpdl -o -iname '*.ppd' \
        -o -iname '*.ppd.gz' -o -iname '*.drv' \) -print -quit)
    if [[ -n "$legacy" ]]; then
        echo "Unexpected classic driver file $legacy" >&2
        exit 1
    fi
}

DESTDIR="$work/install" cmake --install "$build" --prefix /usr
check_install "$work/install"
(cd "$build" && DEB_HOST_ARCH="$target" cpack -G DEB)
shopt -s nullglob
packages=("$build"/*.deb)
if [[ ${#packages[@]} != 1 || $(dpkg-deb -f "${packages[0]}" Architecture) != "$target" ]]; then
    echo "Expected one Debian package for $target" >&2
    exit 1
fi
# CPack allows unpackaged shared libraries. A successful build alone can
# therefore produce a .deb with no PAPPL runtime dependency.
if [[ $(dpkg-deb -f "${packages[0]}" Depends) != *libpappl* ]]; then
    echo "Missing PAPPL dependency. Build using the Debian runtime packages." >&2
    exit 1
fi
dpkg-deb -x "${packages[0]}" "$work/package"
check_install "$work/package"
mkdir -p "$artifacts"
cp -v "${packages[0]}" "$artifacts/"
