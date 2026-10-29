# 0004. SPIR-V binaries executed on Vulkan compute queues

- **Status:** Accepted
- **Date:** 2026-11-11
- **Supersedes:** —
- **Superseded by:** —

## Context

The package must run on the GPU of an ordinary laptop without a vendor SDK, and the
research claims are about what the compiler decides (schedule, memory, fusion), not about
which vendor stack is used. That rules out anything tied to one vendor and pushes toward
an open, loadable instruction format.

Vulkan is the only portable compute API present on Windows, Linux and Android without a
runtime SDK install, and SPIR-V is the only portable instruction format it accepts. The
alternative of shipping GLSL and compiling it on the target machine moves a compiler into
the runtime and puts a shader compiler in the trusted path of every execution.

## Decision

The compiler emits SPIR-V binary modules, one per dispatch, targeting the Vulkan 1.2+
compute feature set. It does not emit graphics pipelines and does not require any vendor
extension. The runtime loads each module as a `VkShaderModule`, binds buffers by descriptor
set and executes a `vkCmdDispatch` sequence read from the plan.

The set of capabilities the compiler may use is not guessed: it comes from a declared
target profile (device limits, workgroup size bounds, subgroup support) recorded in the
package, so a package can be checked against a device before it is executed.

## Alternatives considered

| Alternative | Why it lost |
|---|---|
| GLSL source compiled by glslang at runtime | Moves compilation to the target, makes startup non-deterministic, hides the emitted code from review, and adds a runtime dependency on a shader compiler |
| OpenCL C | Not universally installed, no shared memory model with Vulkan interop, and the dissertation's portability claim weakens |
| CUDA | Single-vendor; contradicts the portability claim outright |
| A CPU reference backend as the primary target | Answers none of RQ2/RQ3 and cannot demonstrate GPU scheduling |
| SPIR-V via `spirv-tools` optimiser as the only pipeline | Still needs an emitter; the optimiser is a later optional stage |

## Consequences

- The emitter has to model device limits, so the target profile becomes a first-class,
  versioned artifact rather than a set of constants in the emitter.
- Validation matters more than usual: a malformed module fails at driver level with a
  message that names nothing useful. `spirv-val` runs in CI over every emitted module, so
  the failure is caught before a driver sees it.
- Debugging uses the validation layer (`VK_LAYER_KHRONOS_validation`), which is a runtime
  dependency of the development build only.
- Workgroup sizing, subgroup behaviour and memory alignment differ per device; the
  scheduler must therefore be driven by the target profile and not by hardcoded numbers.

## Reversal cost

High for the emitter, low for the rest. Codegen sits behind a narrow interface: given a
staged, tiled, bufferised module, produce a module plus metadata. Replacing SPIR-V with
another target means a second implementation of that interface; the passes, the plan
format and the arena planner are unaffected. This is why the interface boundary is drawn
at codegen and documented in `docs/ARCHITECTURE.md`.

## Enforcement

Emitted modules are validated in CI (TF-009) with `spirv-val --target-env vulkan1.2`, and
the runtime rejects a module whose declared capabilities exceed the target profile before
creating any Vulkan object, rather than letting the driver fail later.
