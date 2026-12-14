# Source and claim ledger (TF-082)

Every borrowed claim in the background chapter and comparison table is listed here with a
public source. Sources were consulted as public web pages/repositories; no proprietary or
confidential material was used. Access date for all web sources: 2026-12-14.

| ID | Claim in draft | Where used | Source | Verification note |
|---|---|---|---|---|
| C1 | ONNX provides an IR and operator set documented publicly; TGVC's JSON graph is ONNX-style but not ONNX | background §2.2; related-work | ONNX IR: https://github.com/onnx/onnx/blob/main/docs/IR.md ; ONNX operators: https://onnx.ai/onnx/operators/ | The claim is limited to existence and style; TGVC's schema is defined in this repository (`schemas/tgvc-graph-v1.json`) |
| C2 | LLVM is a typed IR and reusable pass framework | background §2.3; related-work | Lattner and Adve, CGO 2004: https://doi.org/10.1109/CGO.2004.1281665 ; LLVM docs: https://llvm.org/docs/ | Citation is for the general IR/pass idea |
| C3 | MLIR supports multiple dialects and progressive lowering | background §2.3; related-work | Lattner et al., CGO 2021: https://doi.org/10.1109/CGO51591.2021.00030 ; MLIR docs: https://mlir.llvm.org/docs/ | Public MLIR language reference |
| C4 | MLIR and LLVM publish tutorial compilers (Toy, Kaleidoscope) that end at dialect/IR/JIT lessons | background §2.3; related-work | MLIR Toy: https://mlir.llvm.org/docs/Tutorials/Toy/ ; LLVM Kaleidoscope: https://llvm.org/docs/tutorial/ | Characterization follows the published tutorial structure |
| C5 | SPIR-V is a portable specification for shader/compute binaries | background §2.4 | Khronos SPIR-V spec: https://registry.khronos.org/SPIR-V/specs/unified1/SPIRV.html | Public specification |
| C6 | MLIR ships a SPIR-V dialect with serialisation support | background §2.3 | MLIR SPIR-V dialect docs: https://mlir.llvm.org/docs/Dialects/SPIR-V/ | Public documentation; repository uses this dialect |
| C7 | Vulkan compute uses pipelines, shader modules, descriptors, memory and command buffers | background §2.4 | Khronos Vulkan spec: https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html | Public specification; implementation in `lib/Vulkan` |
| C8 | Vulkan device queries do not provide per-operation runtime cost coefficients | background §2.5; `docs/TARGETS.md` | Vulkan spec limits/queries: https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html | Engineering statement; TGVC documents conservative defaults in its schema |
| C9 | IREE is an MLIR-based end-to-end ML compiler with Vulkan/SPIR-V backend support | related-work | IREE project: https://iree.dev/ ; repository: https://github.com/iree-org/iree | Public documentation; scope described broadly |
| C10 | TVM is a graph-level ML compiler with schedules and multiple backends | related-work | Chen et al., OSDI 2018: https://www.usenix.org/conference/osdi18/presentation/chen ; https://arxiv.org/abs/1802.04799 | Public paper and documentation |
| C11 | XLA/OpenXLA compiles HLO graphs to multiple accelerators | related-work | OpenXLA: https://openxla.org/xla | Public documentation; no performance comparison is made |
| C12 | PyTorch compiles Python models with TorchDynamo/Inductor | related-work | PyTorch compiler docs: https://pytorch.org/docs/stable/torch.compiler.html | Public documentation |
| C13 | ONNX Runtime executes ONNX models with execution providers | related-work | ONNX Runtime: https://onnxruntime.ai/docs/execution-providers/ | Public documentation; no specific provider capability is claimed |
| C14 | TensorFlow Lite has a GPU delegate for mobile acceleration | related-work | TensorFlow Lite GPU delegate: https://www.tensorflow.org/lite/performance/gpu | Public documentation |
| C15 | TensorRT is an NVIDIA SDK for inference optimisation | related-work | NVIDIA TensorRT: https://developer.nvidia.com/tensorrt | Public product documentation; no vendor internals used |
| C16 | ncnn and MNN are mobile inference frameworks with Vulkan support | related-work | ncnn: https://github.com/Tencent/ncnn ; MNN: https://github.com/alibaba/MNN | Public repositories; characterization is deliberately limited |
| C17 | glslang, DXC and SPIRV-Tools are shader toolchains/validators | related-work | glslang: https://github.com/KhronosGroup/glslang ; DXC: https://github.com/microsoft/DirectXShaderCompiler ; SPIRV-Tools: https://github.com/KhronosGroup/SPIRV-Tools | Public repositories |

## Own-repository claims

Claims about TGVC itself are checked against this repository: the operator matrix in
`schemas/tgvc-operators-v1.json`, the pipeline in `docs/ARCHITECTURE.md`, the target profile
schema in `schemas/target-profile-v1.json`, and the tests in `tests/`. Those are not
"borrowed" claims and need no external source; they are checked by the build and test suite.

## Provenance statement

All sources above are public specifications, papers, or open-source project documentation.
No proprietary Arm material, confidential vendor documents, proprietary model formats, or
internal hardware details have been used. The repository's target profiles are deliberately
fictional or generated from public Vulkan capability queries, and do not encode undocumented
vendor characteristics.
