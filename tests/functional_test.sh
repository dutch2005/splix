#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Exercise real CUPS Raster framing offline without changing any printer settings.
set -euo pipefail

build_dir=${1:-build}
ppd_dir=$(cd "$(dirname "$0")/../ppd" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME="$tmp" CUPS_SERVER="$tmp/no-cups.sock" PRINTER="splix-test"

for mode in mono color; do
    if [[ $mode == mono ]]; then
        export PPD="$ppd_dir/ml1520.ppd"
    else
        export PPD="$ppd_dir/clp500.ppd"
    fi
    "$build_dir/raster_fixture" write "$mode" >"$tmp/job.ras"
    filter=("$build_dir/rastertoqpdl" 1 testuser test-document 1 "")
    timeout 30s "${filter[@]}" <"$tmp/job.ras" >"$tmp/output.qpdl"
    "$build_dir/raster_fixture" check "$mode" <"$tmp/output.qpdl"

    # A missing byte on the last row of the second page must fail the job.
    head -c -1 "$tmp/job.ras" >"$tmp/short.ras"
    status=0
    timeout 30s "${filter[@]}" "$tmp/short.ras" >/dev/null || status=$?
    if [[ $status != 4 ]]; then
        echo "Expected a raster error for truncated $mode data, got exit status $status" >&2
        exit 1
    fi
done
