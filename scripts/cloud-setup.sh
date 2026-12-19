#!/usr/bin/env bash
# Prepare a fresh Debian/Ubuntu container (e.g. a Claude Code cloud
# environment) to build and test SpliX. Run as root; safe to re-run.
#
# clang-tidy, when present, is enabled automatically by cmake/SpliXOptions.cmake.
# Some images ship a clang-tidy that cannot parse libstdc++'s <expected>,
# which turns every translation unit into an error, so it is turned off here
# (CI does not have clang-tidy installed either).
set -euo pipefail

export DEBIAN_FRONTEND=noninteractive
apt-get update -y
apt-get install -y --no-install-recommends \
  build-essential cmake ninja-build pkg-config ccache xxd \
  cups libcups2-dev libcupsimage2-dev libjbig-dev

cd "$(dirname "$0")/.."
cmake --preset linux-debug -DCLANG_TIDY_EXE=OFF
cmake --build --preset linux-debug --parallel

# Run the tests with: ctest --test-dir build-debug --output-on-failure
