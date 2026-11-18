#!/usr/bin/env bash
# The mechanical half of the definition of done.
#
# Runs everything a reviewer would otherwise have to run by hand - configure,
# build, test, format, docs links - and stops at the first failure with the
# command that reproduces it. The human half (reading the diff, checking that
# the ticket's evidence matches its claim) stays with the reviewer; see
# docs/TRIAGE.md.
#
# Usage:
#   scripts/presubmit.sh            # everything
#   scripts/presubmit.sh --quick    # skip formatting and docs link checks
set -uo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${TGVC_BUILD_DIR:-${root}/build}"
quick=0
for argument in "$@"; do
  case "${argument}" in
    --quick) quick=1 ;;
    -h|--help)
      sed -n '2,12p' "${BASH_SOURCE[0]}"
      exit 0
      ;;
    *)
      echo "unknown argument: ${argument}" >&2
      exit 2
      ;;
  esac
done

failures=0

step() {
  local name="$1"
  shift
  printf '\n== %s ==\n' "${name}"
  if "$@"; then
    printf '   ok\n'
  else
    local status=$?
    printf '   FAILED (exit %d)\n' "${status}"
    failures=$((failures + 1))
  fi
}

format_check() {
  if ! command -v clang-format >/dev/null 2>&1; then
    echo "   skipped: clang-format is not installed (pip install clang-format)"
    return 0
  fi
  local files
  files=$(git -C "${root}" ls-files '*.h' '*.hpp' '*.cpp' | sed "s|^|${root}/|")
  if [[ -z "${files}" ]]; then
    echo "   no C++ sources to check"
    return 0
  fi
  echo "   clang-format $(clang-format --version | awk '{print $3}')"
  # shellcheck disable=SC2086
  clang-format --dry-run --Werror ${files}
}

docs_check() {
  if [[ -x "${root}/scripts/check-docs.sh" ]]; then
    "${root}/scripts/check-docs.sh" "${root}"
  else
    echo "   skipped: scripts/check-docs.sh is not executable"
  fi
}

if [[ ! -f "${build_dir}/CMakeCache.txt" ]]; then
  step "configure" cmake -S "${root}" -B "${build_dir}" -DCMAKE_BUILD_TYPE=Debug
fi
step "build" cmake --build "${build_dir}" -j
step "tests" ctest --test-dir "${build_dir}" --output-on-failure
if [[ "${quick}" -eq 0 ]]; then
  step "format" format_check
  step "docs links" docs_check
fi

printf '\n'
if [[ "${failures}" -ne 0 ]]; then
  printf 'presubmit: %d step(s) failed. Fix the first failure above; each step prints the\n' "${failures}"
  printf 'command it ran, so it can be reproduced on its own.\n'
  exit 1
fi
printf 'presubmit: all steps passed.\n'
