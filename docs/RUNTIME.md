# The Vulkan runtime foundation

The runtime is the half of the project that runs a package. This document covers the part
that exists today: opening the loader, choosing a device, and owning the handles that make a
compute submission possible.

## Why the loader is opened at run time

`libvulkan.so` is not linked. [lib/Vulkan/Loader.cpp](../lib/Vulkan/Loader.cpp) `dlopen`s the
loader and resolves entry points through `vkGetInstanceProcAddr`, which buys three things:

- a build machine needs no Vulkan SDK, only the pinned headers (TF-042's
  `deps/manifest.json` records the decision, and CI needs no GPU to compile);
- a machine without a driver fails with a sentence — `no Vulkan loader found (tried
  libvulkan.so.1 and libvulkan.so)` — instead of a dynamic-linker abort before `main`;
- the tests that need a device skip with that reason and the tests that do not are unaffected.

The vocabulary is deliberately small: a missing loader is *unavailable*, not an error. Only a
loader that exists but misbehaves is an error.

## Choosing a device

Selection is pure logic over `DeviceRecord` values, which is what makes it testable without a
GPU: [lib/Vulkan/Context.cpp](../lib/Vulkan/Context.cpp) `selectDevice` takes the candidate
list and the `Requirements` and returns either an index or a reason.

A candidate is rejected when:

| Requirement | Rejection |
|---|---|
| a compute queue | `no compute queue` |
| storage buffers, when required | `no storage buffer support` |
| `minWorkgroupInvocations` | `max workgroup invocations 32 < 128` |
| `minLocalMemoryBytes` | `local memory 16384 < 65536` |
| `minStorageBufferRange` | `storage buffer range 268435456 < 1073741824` |

When nothing matches, the reason lists every candidate with the values that failed, so the
message answers "why did this machine not work" without a second run. An empty candidate list
says so plainly.

The first acceptable device wins. The project has no preference ordering yet — a schedule
compiled for a profile is portable across devices, so "first that fits" is a complete rule
until TF-043 adds capability-driven selection.

## Owning the handles

`Context` owns an instance, a device, a compute queue and a command pool, and destroys them in
that order (pool, device, instance) in its destructor.
[include/TGVC/Vulkan/Context.h](../include/TGVC/Vulkan/Context.h) exposes
`Context::liveContexts()`, which exists so a test can assert that destruction actually
released everything: a leak becomes a failing count rather than a crash somewhere later.

Every failure path in `Create` destroys what it created before returning its error, and the
tests check that too — a failed construction must not leave an instance behind.

| Failure | Message |
|---|---|
| no loader | `no Vulkan loader found (tried libvulkan.so.1 and libvulkan.so)` |
| no instance | `vkCreateInstance failed with VkResult -9 (Vulkan 1.2 is required)` |
| no devices | `no Vulkan devices were enumerated; a driver or a software rasteriser such as lavapipe is required` |
| nothing matches | the per-candidate reason from `selectDevice` |
| no device functions | `the Vulkan instance does not expose the functions the runtime needs` |

## Executing a compiled kernel

`SingleKernelExecutor::Run` in [runtime/src/Executor.cpp](../runtime/src/Executor.cpp) takes a
`KernelManifest`, the serialized SPIR-V words and one float vector per input buffer, and
returns the single output vector. It uploads each input into a host-visible storage buffer,
binds the buffers at the descriptor set and binding numbers the manifest records, records a
compute dispatch with the manifest's workgroup grid, waits on a fence, and downloads the
output.

Every failure names the stage and the object, for example `upload: in0: vkMapMemory failed
with VkResult -1` or `input: add_2x2: expected 2 input buffers but got 1`. Stages are
`manifest`, `input`, `vulkan`, `allocate`, `upload`, `descriptor`, `pipeline`, `dispatch`
and `readback`.

`uploadBuffer` and `downloadBuffer` are the buffer helpers: they map the allocation, copy,
and flush or invalidate the mapped range before returning. A partial input list or a wrong
element count is rejected before any Vulkan object is created.

## One command from graph to device output

`tgvc-run` wires the compiler and the runtime together. It imports the graph, lowers it to
Linalg and SPIR-V, writes `main.spv` and `manifest.json` into the artifacts directory,
loads both back from disk, runs the kernel on the selected Vulkan device and prints the
output buffers as JSON:

```sh
printf '{"in0": [1, 2, 3, 4], "in1": [10, 20, 30, 40]}\n' > /tmp/inputs.json
tgvc-run --graph tests/fixtures/add_2x2.json --inputs /tmp/inputs.json --artifacts /tmp/tgvc-demo
```

## Testing

`tests/runtime/` holds unit cases over `selectDevice`, which always run, and integration
cases that create a real instance and run the Add kernel end to end. The integration cases
`GTEST_SKIP()` with the loader's own message when there is no driver or no device that
satisfies the default requirements.

`tests/e2e/test_add_vulkan.py` exercises the whole path through `tgvc-run`: the
deterministic `add_2x2` fixture, Add graphs at element counts around the 64-thread
workgroup boundary, and randomized cases with recorded seeds, all compared against NumPy.
It skips with an explicit message when the host has no usable Vulkan device.

The suite is registered only when the Vulkan headers were fetched, matching the MLIR and lit
guards: a missing dependency skips work instead of breaking the build. The integration cases
run against lavapipe on CI, so the runtime path is exercised without a GPU.
