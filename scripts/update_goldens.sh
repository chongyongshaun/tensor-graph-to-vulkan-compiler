#!/usr/bin/env bash
# Regenerate the golden files and show exactly what changed.
#
# Goldens are expectations that a reviewer has read. Updating them is therefore
# an explicit act: this script sets the update flag, runs the suites that own
# goldens, and prints the diff. Nothing is committed automatically - the diff is
# the artifact a reviewer approves.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${root}/build"

if [[ ! -f "${build_dir}/CMakeCache.txt" ]]; then
  echo "no build directory at ${build_dir}; configure it first:" >&2
  echo "  cmake -S ${root} -B ${build_dir} -DCMAKE_BUILD_TYPE=Debug" >&2
  exit 1
fi

cmake --build "${build_dir}" >/dev/null
env TGVC_UPDATE_GOLDENS=1 ctest --test-dir "${build_dir}" --output-on-failure "$@"

echo
echo "golden files updated; review the diff:"
git -C "${root}" --no-pager diff -- tests/golden
