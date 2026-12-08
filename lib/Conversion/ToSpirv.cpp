#include "TGVC/Conversion/ToSpirv.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/Linalg/IR/Linalg.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVAttributes.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVDialect.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVOps.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVTypes.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/SymbolTable.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Target/SPIRV/Serialization.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"
#include <limits>
#include <string>

using namespace mlir;

namespace tgvc {
namespace {

constexpr int64_t kSafeLocalSize = 64;

bool isElementwise(linalg::GenericOp generic) {
  for (utils::IteratorType iterator : generic.getIteratorTypesArray()) {
    if (iterator != utils::IteratorType::parallel) {
      return false;
    }
  }
  return true;
}

mlir::LogicalResult findKernel(func::FuncOp function, linalg::GenericOp& kernel) {
  mlir::SmallVector<linalg::GenericOp> generics;
  function.walk([&](linalg::GenericOp generic) { generics.push_back(generic); });
  if (generics.empty()) {
    return mlir::success();
  }
  if (generics.size() > 1) {
    function.emitError("lower-to-spirv: function contains multiple kernels");
    return mlir::failure();
  }
  kernel = generics.front();
  return mlir::success();
}

mlir::FailureOr<mlir::RankedTensorType> kernelType(linalg::GenericOp kernel) {
  if (kernel.getNumDpsInits() != 1 || kernel.getResultTypes().size() != 1) {
    kernel.emitError("lower-to-spirv: kernel must have exactly one result");
    return mlir::failure();
  }
  auto type = mlir::dyn_cast<mlir::RankedTensorType>(kernel.getResultTypes().front());
  if (!type || !type.hasStaticShape()) {
    kernel.emitError("lower-to-spirv: kernel result must be a static ranked tensor");
    return mlir::failure();
  }
  if (!type.getElementType().isF32()) {
    kernel.emitError("lower-to-spirv: only float32 tensors are supported");
    return mlir::failure();
  }
  if (type.getNumElements() <= 0) {
    kernel.emitError("lower-to-spirv: kernel result must not be empty");
    return mlir::failure();
  }
  for (mlir::Value input : kernel.getDpsInputs()) {
    auto inputType = mlir::dyn_cast<mlir::RankedTensorType>(input.getType());
    if (!inputType || inputType != type) {
      kernel.emitError("lower-to-spirv: kernel inputs must have the result's shape and type");
      return mlir::failure();
    }
  }
  return type;
}

bool isZeroConstant(mlir::Value value) {
  auto constant = value.getDefiningOp<mlir::arith::ConstantOp>();
  if (!constant) {
    return false;
  }
  auto attribute = mlir::dyn_cast<mlir::FloatAttr>(constant.getValue());
  return attribute && attribute.getValueAsDouble() == 0.0;
}

mlir::LogicalResult lowerKernel(linalg::GenericOp kernel,
                                mlir::FailureOr<mlir::RankedTensorType> type, func::FuncOp function,
                                mlir::ModuleOp module) {
  if (mlir::failed(type)) {
    return mlir::failure();
  }
  mlir::RankedTensorType tensorType = *type;
  if (!isElementwise(kernel)) {
    kernel.emitError("lower-to-spirv: only elementwise (all-parallel) kernels are supported");
    return mlir::failure();
  }

  mlir::MLIRContext* context = module.getContext();
  mlir::OpBuilder builder(context);
  mlir::Location location = kernel.getLoc();

  auto vce = spirv::VerCapExtAttr::get(
      spirv::Version::V_1_3, llvm::ArrayRef<spirv::Capability>{spirv::Capability::Shader},
      llvm::ArrayRef<spirv::Extension>{spirv::Extension::SPV_KHR_storage_buffer_storage_class},
      context);

  builder.setInsertionPointAfter(function);
  std::string moduleName = function.getSymName().str() + "_kernel";
  auto spirvModule =
      builder.create<spirv::ModuleOp>(location, spirv::AddressingModel::Logical,
                                      spirv::MemoryModel::GLSL450, vce, moduleName);
  builder.setInsertionPointToEnd(&spirvModule.getRegion().front());

  mlir::Type f32 = mlir::Float32Type::get(context);
  mlir::Type i32 = mlir::IntegerType::get(context, 32);
  const int64_t count = tensorType.getNumElements();
  if (count > std::numeric_limits<int32_t>::max()) {
    kernel.emitError("lower-to-spirv: tensor is too large for a single 32-bit index");
    return mlir::failure();
  }

  auto arrayType = spirv::ArrayType::get(f32, static_cast<unsigned>(count), 4u);
  auto structType = spirv::StructType::get(llvm::ArrayRef<mlir::Type>{arrayType},
                                           llvm::ArrayRef<uint32_t>{0u});
  auto pointerType = spirv::PointerType::get(structType, spirv::StorageClass::StorageBuffer);

  const unsigned inputCount = kernel.getNumDpsInputs();
  mlir::SmallVector<spirv::GlobalVariableOp> buffers;
  for (unsigned index = 0; index < inputCount + 1; ++index) {
    std::string name = index < inputCount ? "in" + std::to_string(index) : "out";
    buffers.push_back(builder.create<spirv::GlobalVariableOp>(location, pointerType, name, 0u,
                                                              index));
  }

  auto invocationPointerType = spirv::PointerType::get(
      mlir::VectorType::get({3}, i32), spirv::StorageClass::Input);
  auto invocationId = builder.create<spirv::GlobalVariableOp>(
      location, invocationPointerType, "gl_GlobalInvocationID",
      spirv::BuiltIn::GlobalInvocationId);

  auto kernelFunction =
      builder.create<spirv::FuncOp>(location, "main", builder.getFunctionType({}, {}));
  mlir::Block* entry = kernelFunction.addEntryBlock();
  builder.setInsertionPointToEnd(entry);

  auto idAddress = builder.create<spirv::AddressOfOp>(location, invocationId);
  auto idValue = builder.create<spirv::LoadOp>(location, idAddress);
  auto invocation = builder.create<spirv::CompositeExtractOp>(
      location, idValue, llvm::ArrayRef<int32_t>{0});
  auto elementCount =
      builder.create<spirv::ConstantOp>(location, i32, builder.getI32IntegerAttr(static_cast<int32_t>(count)));
  auto zeroIndex =
      builder.create<spirv::ConstantOp>(location, i32, builder.getI32IntegerAttr(0));
  auto inBounds = builder.create<spirv::ULessThanOp>(location, invocation, elementCount);

  auto elementAddress = [&](mlir::OpBuilder& target, spirv::GlobalVariableOp variable) {
    auto base = target.create<spirv::AddressOfOp>(location, variable);
    return target.create<spirv::AccessChainOp>(location, base,
                                               mlir::ValueRange{zeroIndex, invocation});
  };

  mlir::SmallVector<mlir::Value> loadedInputs;
  for (unsigned index = 0; index < inputCount; ++index) {
    loadedInputs.push_back(builder.create<spirv::LoadOp>(location, elementAddress(builder, buffers[index])));
  }

  bool failed = false;
  bool produced = false;
  spirv::SelectionOp::createIfThen(
      location, inBounds,
      [&](mlir::OpBuilder& thenBuilder) -> void {
        mlir::Block& body = kernel.getRegion().front();
        mlir::DenseMap<mlir::Value, mlir::Value> values;
        auto arguments = body.getArguments();
        for (unsigned index = 0; index < inputCount; ++index) {
          values[arguments[index]] = loadedInputs[index];
        }
        for (mlir::Operation& operation : body.without_terminator()) {
          auto fail = [&](const llvm::Twine& message) {
            failed = true;
            operation.emitError("lower-to-spirv: ") << message;
          };
          if (auto constant = mlir::dyn_cast<mlir::arith::ConstantOp>(operation)) {
            auto attribute = mlir::dyn_cast<mlir::FloatAttr>(constant.getValue());
            if (!attribute) {
              fail("only float constants are supported");
              return;
            }
            values[constant.getResult()] = thenBuilder.create<spirv::ConstantOp>(
                location, f32, attribute);
            continue;
          }
          if (auto add = mlir::dyn_cast<mlir::arith::AddFOp>(operation)) {
            auto left = values.lookup(add.getLhs());
            auto right = values.lookup(add.getRhs());
            if (!left || !right) {
              fail("add operand is not available");
              return;
            }
            values[add.getResult()] = thenBuilder.create<spirv::FAddOp>(location, left, right);
            continue;
          }
          if (auto multiply = mlir::dyn_cast<mlir::arith::MulFOp>(operation)) {
            auto left = values.lookup(multiply.getLhs());
            auto right = values.lookup(multiply.getRhs());
            if (!left || !right) {
              fail("multiply operand is not available");
              return;
            }
            values[multiply.getResult()] =
                thenBuilder.create<spirv::FMulOp>(location, left, right);
            continue;
          }
          if (auto maximum = mlir::dyn_cast<mlir::arith::MaxNumFOp>(operation)) {
            bool leftZero = isZeroConstant(maximum.getLhs());
            bool rightZero = isZeroConstant(maximum.getRhs());
            if (leftZero == rightZero) {
              fail("relu requires one operand to be the zero constant");
              return;
            }
            mlir::Value input = values.lookup(leftZero ? maximum.getRhs() : maximum.getLhs());
            if (!input) {
              fail("relu operand is not available");
              return;
            }
            mlir::Value zero = thenBuilder.create<spirv::ConstantOp>(
                location, f32, builder.getF32FloatAttr(0.0));
            mlir::Value positive =
                thenBuilder.create<spirv::FOrdGreaterThanOp>(location, input, zero);
            values[maximum.getResult()] =
                thenBuilder.create<spirv::SelectOp>(location, positive, input, zero);
            continue;
          }
          fail("unsupported operation inside the kernel");
          return;
        }
        auto yield = mlir::cast<mlir::linalg::YieldOp>(body.getTerminator());
        mlir::Value yielded = values.lookup(yield.getValues().front());
        if (!yielded) {
          failed = true;
          yield.emitError("lower-to-spirv: kernel result is not available");
          return;
        }
        thenBuilder.create<spirv::StoreOp>(location, elementAddress(thenBuilder, buffers[inputCount]),
                                           yielded);
        produced = true;
      },
      builder);

  if (failed) {
    return mlir::failure();
  }
  if (!produced) {
    kernel.emitError("lower-to-spirv: kernel body is empty");
    return mlir::failure();
  }
  builder.create<spirv::ReturnOp>(location);

  builder.setInsertionPointToEnd(&spirvModule.getRegion().front());
  builder.create<spirv::EntryPointOp>(
      location, spirv::ExecutionModel::GLCompute, kernelFunction,
      llvm::ArrayRef<mlir::Attribute>{mlir::SymbolRefAttr::get(context, "gl_GlobalInvocationID")});
  builder.create<spirv::ExecutionModeOp>(
      location, kernelFunction, spirv::ExecutionMode::LocalSize,
      llvm::ArrayRef<int32_t>{static_cast<int32_t>(kSafeLocalSize), 1, 1});
  return mlir::success();
}

struct LowerToSpirvPass
    : mlir::PassWrapper<LowerToSpirvPass, mlir::OperationPass<mlir::ModuleOp>> {
  MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(LowerToSpirvPass)

  llvm::StringRef getArgument() const final { return "lower-to-spirv"; }
  llvm::StringRef getDescription() const final {
    return "Lower an elementwise linalg.generic kernel to a SPIR-V compute module";
  }

  void getDependentDialects(mlir::DialectRegistry& registry) const override {
    registry.insert<spirv::SPIRVDialect>();
  }

  void runOnOperation() override {
    mlir::ModuleOp module = getOperation();
    bool lowered = false;
    llvm::SmallVector<func::FuncOp> functions(module.getOps<func::FuncOp>());
    for (func::FuncOp function : functions) {
      linalg::GenericOp kernel;
      if (mlir::failed(findKernel(function, kernel))) {
        signalPassFailure();
        return;
      }
      if (!kernel) {
        continue;
      }
      mlir::FailureOr<mlir::RankedTensorType> type = kernelType(kernel);
      if (mlir::failed(lowerKernel(kernel, type, function, module))) {
        signalPassFailure();
        return;
      }
      function.erase();
      lowered = true;
    }
    if (!lowered) {
      module.emitError("lower-to-spirv: no elementwise kernel found");
      signalPassFailure();
    }
  }
};

} // namespace

std::unique_ptr<mlir::Pass> createLowerToSpirvPass() {
  return std::make_unique<LowerToSpirvPass>();
}

mlir::FailureOr<support::KernelManifest> deriveKernelManifest(mlir::ModuleOp module) {
  spirv::ModuleOp spirvModule;
  module.walk([&](spirv::ModuleOp candidate) {
    if (!spirvModule) {
      spirvModule = candidate;
    }
  });
  if (!spirvModule) {
    module.emitError("manifest: no SPIR-V module found");
    return mlir::failure();
  }

  support::KernelManifest manifest;
  if (auto outerName = module->getAttrOfType<mlir::StringAttr>(mlir::SymbolTable::getSymbolAttrName())) {
    manifest.name = outerName.getValue().str();
  } else {
    manifest.name = spirvModule.getSymName().value_or("kernel").str();
  }

  for (spirv::EntryPointOp entry : spirvModule.getOps<spirv::EntryPointOp>()) {
    if (!manifest.entryPoint.empty()) {
      entry.emitError("manifest: multiple entry points");
      return mlir::failure();
    }
    manifest.entryPoint = entry.getFn().str();
  }
  if (manifest.entryPoint.empty()) {
    spirvModule.emitError("manifest: no entry point");
    return mlir::failure();
  }

  for (spirv::ExecutionModeOp mode : spirvModule.getOps<spirv::ExecutionModeOp>()) {
    if (mode.getExecutionMode() != spirv::ExecutionMode::LocalSize) {
      continue;
    }
    manifest.workgroupSize.clear();
    for (mlir::Attribute value : mode.getValues().getValue()) {
      if (auto integer = mlir::dyn_cast<mlir::IntegerAttr>(value)) {
        manifest.workgroupSize.push_back(static_cast<uint32_t>(integer.getInt()));
      }
    }
  }
  if (manifest.workgroupSize.size() != 3) {
    spirvModule.emitError("manifest: expected a LocalSize execution mode");
    return mlir::failure();
  }

  llvm::SmallVector<spirv::GlobalVariableOp> variables;
  spirvModule.walk([&](spirv::GlobalVariableOp variable) {
    auto pointerType = mlir::dyn_cast<spirv::PointerType>(variable.getType());
    if (pointerType && pointerType.getStorageClass() == spirv::StorageClass::StorageBuffer) {
      variables.push_back(variable);
    }
  });
  if (variables.size() < 2) {
    spirvModule.emitError("manifest: expected at least one input and one output buffer");
    return mlir::failure();
  }

  for (size_t index = 0; index < variables.size(); ++index) {
    spirv::GlobalVariableOp variable = variables[index];
    auto pointerType = mlir::cast<spirv::PointerType>(variable.getType());
    auto structType = mlir::dyn_cast<spirv::StructType>(pointerType.getPointeeType());
    if (!structType || structType.getNumElements() != 1) {
      variable.emitError("manifest: buffer must be a struct with one array member");
      return mlir::failure();
    }
    auto arrayType = mlir::dyn_cast<spirv::ArrayType>(structType.getElementType(0));
    if (!arrayType) {
      variable.emitError("manifest: buffer must contain an array");
      return mlir::failure();
    }
    const uint64_t count = arrayType.getNumElements();
    if (manifest.elementCount == 0) {
      manifest.elementCount = count;
    } else if (manifest.elementCount != count) {
      variable.emitError("manifest: all buffers must have the same element count");
      return mlir::failure();
    }
    support::KernelBuffer buffer;
    buffer.name = variable.getSymName().str();
    buffer.role = index + 1 == variables.size() ? "output" : "input";
    buffer.binding = variable.getBinding().value_or(0);
    buffer.descriptorSet = variable.getDescriptorSet().value_or(0);
    buffer.elementCount = count;
    buffer.sizeBytes = count * 4;
    manifest.buffers.push_back(std::move(buffer));
  }

  const uint64_t localSize = manifest.workgroupSize[0];
  const uint64_t groups = (manifest.elementCount + localSize - 1) / localSize;
  manifest.workgroups = {static_cast<uint32_t>(groups), 1, 1};
  return manifest;
}

mlir::LogicalResult serializeSpirvModule(mlir::ModuleOp module,
                                         llvm::SmallVectorImpl<uint32_t>& binary) {
  spirv::ModuleOp found;
  module.walk([&](spirv::ModuleOp candidate) {
    if (!found) {
      found = candidate;
    }
  });
  if (!found) {
    module.emitError("no SPIR-V module to serialize");
    return mlir::failure();
  }
  return spirv::serialize(found, binary);
}

} // namespace tgvc
