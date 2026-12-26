#!/usr/bin/env bash
# Keep the original CI simulator entry point on the same path as local Docker tests.
set -euo pipefail
exec bash "$(dirname "${BASH_SOURCE[0]}")/run_tests_docker.sh" "$@"
