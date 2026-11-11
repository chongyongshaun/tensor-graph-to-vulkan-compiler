# Continuous integration

CI exists to make three claims checkable on every push: the project builds with
the pinned toolchain, the tests pass, and the code and documentation are
internally consistent. Each claim is a separate job so a failure points at one
thing.

## Jobs

| Job | What it does | Local equivalent |
|---|---|---|
| `build and test (debug)` | Configure, build and test the default preset | `cmake --preset debug && cmake --build --preset debug && ctest --preset debug` |
| `build and test (release)` | Same with optimisations; catches what `-O2` changes | `cmake --preset release && cmake --build --preset release && ctest --preset release` |
| `build and test (asan)` | ASan and UBSan build (GCC) | `cmake --preset asan && cmake --build --preset asan && ctest --preset asan` |
| `formatting` | `clang-format --dry-run --Werror` over every tracked C++ file | `clang-format --dry-run --Werror $(git ls-files '*.cpp' '*.h')` |
| `documentation links` | Every relative Markdown link resolves | `bash scripts/check-docs.sh` |

Every job starts with `scripts/bootstrap.sh check`, so a missing or old tool is
reported as such instead of surfacing later as a confusing compiler error.

## Presets

`CMakePresets.json` defines the three configurations CI uses, so a local run and
a CI run cannot disagree about flags:

| Preset | Build type | Notes |
|---|---|---|
| `debug` | Debug | Everyday development; assertions on |
| `release` | Release | Optimised; the same tests must pass |
| `asan` | RelWithDebInfo | `TGVC_ENABLE_SANITIZERS=ON`; `ASAN_OPTIONS=detect_leaks=0:abort_on_error=1`, `UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1` |

Leak detection is off in the sanitizer preset because the test binaries are
short-lived processes whose allocator state at exit is not the property under
test; abort-on-error and halt-on-error are on so a sanitizer finding fails the
run instead of scrolling past.

## Formatting

The style is defined by `.clang-format` (LLVM base, 100 columns, two-space
indent, left-aligned pointers) and enforced with `--dry-run --Werror`.

CI pins `clang-format==18.1.8`. If your local version disagrees with CI, the CI
version wins: run the pinned one in a virtual environment before pushing.

```bash
python3 -m venv .venv && .venv/bin/pip install "clang-format==18.1.8"
.venv/bin/clang-format --dry-run --Werror $(git ls-files '*.cpp' '*.h')
```

## What CI deliberately does not do

- **No GPU.** The runner has no Vulkan device. Compiler-side tests run there;
  anything needing a device is marked and skipped with an explicit reason until
  the lavapipe job in M2 (risk R10).
- **No coverage gate.** A percentage gate rewards testing trivia. The evaluation
  plan measures correctness and performance, not line coverage.
- **No dependency download inside the test step.** FetchContent runs at configure
  time, pinned by SHA-256, so a compromised upstream cannot change the test run.

## When CI fails

1. Reproduce locally with the same preset; the flags are identical by design.
2. If the failure is a formatting diff, run the pinned `clang-format` rather than
   hand-editing.
3. If the failure is a broken documentation link, fix the link or the file it
   points at — do not delete the sentence, because the sentence is the content.
