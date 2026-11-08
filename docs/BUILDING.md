# Building TGVC

## Quick start

```bash
scripts/bootstrap.sh check          # is the toolchain here?
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

The build produces `build/bin/tgvc` plus the `tgvc_support` and `tgvc_runtime`
libraries. Installation is opt-in:

```bash
cmake --install build --prefix /tmp/tgvc-stage
```

## Toolchain

The pinned set lives in `deps/manifest.json`; this section explains the choices.
`scripts/bootstrap.sh check` reports what is present, what is missing, and how to
install it.

| Tool | Minimum | Needed for | Notes |
|---|---|---|---|
| CMake | 3.28 | everything | Presets and `URL_HASH` behaviour used by the dependency file |
| C++ compiler | GCC 13 / Clang 17 | everything | The code requires C++20: concepts, `std::span`, `<=>` |
| Ninja | 1.11 | everything | The documented build path; Make also works but is not the supported default |
| Python 3 | 3.10 | bootstrap check, oracles, Python tests | Only the standard library is required by the check |
| clang-format | 17 | formatting gate | Any recent version; CI pins one |
| pytest | 8 | Python test layer (TF-008) | Only needed for that layer |
| lit | 18 | behavioural test layer (TF-008) | Only needed for that layer |

A convenient way to get Ninja, pytest, lit and clang-format without touching the
system is a virtual environment:

```bash
python3 -m venv .venv
.venv/bin/pip install ninja pytest lit clang-format
export PATH="$PWD/.venv/bin:$PATH"
scripts/bootstrap.sh check
```

## Third-party code

Two libraries are fetched at configure time and pinned by SHA-256 in
`cmake/Dependencies.cmake`:

| Library | Version | Licence |
|---|---|---|
| googletest | 1.15.2 | BSD-3-Clause |
| nlohmann/json | 3.11.3 | MIT |

The hashes are duplicated in `deps/manifest.json` on purpose: the manifest
documents what the build fetches, and the dependency file is what actually
enforces it. A mismatch fails the configure step with a hash error rather than
silently building with different code.

Upgrading a library means changing both places in one commit, with the licence
and provenance entries reviewed first (`docs/PROVENANCE.md`).

## Platforms

Linux is the supported development platform. macOS should work with the same
tools; Windows is supported only through WSL, because the scripts are POSIX shell.
This is a deliberate scope decision: cross-platform build scripts would spend
effort that belongs in the compiler.

## Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `install TARGETS given target "tgvc" which does not exist` | `tools/` was added to the root but never created | Check `add_subdirectory(tools)` matches the directory tree |
| `Could NOT find Ninja` | Ninja not installed | `pip install ninja` or drop `-G Ninja` |
| FetchContent hash mismatch | A cached archive from an older pin | Delete the build directory, reconfigure |
| `scripts/bootstrap.sh: command not found` | Script not executable | Run it as `bash scripts/bootstrap.sh check`, or `chmod +x` |
