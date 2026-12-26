#!/usr/bin/env bash
# Usage: bash tests/run_tests_docker.sh [amd64|arm64|armhf|i386|riscv64]
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
target=${1:-amd64}
case "$target" in
    amd64|arm64|armhf|i386|riscv64) ;;
    *) echo "Unsupported Debian architecture $target" >&2; exit 2 ;;
esac

image="splix-builder:$target"
root=$PWD
if [[ -n "${MSYSTEM:-}" ]]; then
    export MSYS_NO_PATHCONV=1
    root=$(pwd -W)
fi

# Send only the Dockerfile. The checkout is mounted read-only at run time.
docker build --platform linux/amd64 --build-arg "DEB_ARCH=$target" -t "$image" - < Dockerfile
mkdir -p artifacts
docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" \
    -e HOME=/tmp -e SPLIX_ARTIFACTS=/output \
    -v "$root:/workspace:ro" -v "$root/artifacts:/output" \
    "$image" bash tests/test_build.sh "$target"
