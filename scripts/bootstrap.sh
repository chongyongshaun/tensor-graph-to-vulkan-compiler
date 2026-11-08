#!/usr/bin/env bash
# Bootstrap entry point for the TGVC toolchain.
#
#   scripts/bootstrap.sh check    verify the pinned toolchain (default)
#
# The check reads deps/manifest.json, so the manifest and the check cannot
# drift apart. It exits non-zero when a required tool is missing or too old.
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(dirname "$script_dir")"
command="${1:-check}"

usage() {
    cat <<'USAGE'
usage: scripts/bootstrap.sh [check]

  check   verify that the toolchain in deps/manifest.json is present (default)

The check installs nothing. Missing tools are reported with an install hint;
see docs/BUILDING.md for the full setup.
USAGE
}

case "$command" in
    check)
        python3 "$repo_root/scripts/check_dependencies.py"
        ;;
    -h|--help|help)
        usage
        ;;
    *)
        echo "error: unknown command '$command'" >&2
        usage >&2
        exit 2
        ;;
esac
