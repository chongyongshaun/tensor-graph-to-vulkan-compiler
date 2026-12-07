#pragma once

#include "llvm/ADT/SmallVector.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Pass/Pass.h"
#include "mlir/Support/LogicalResult.h"
#include <cstdint>
#include <memory>

namespace tgvc {

std::unique_ptr<mlir::Pass> createLowerToSpirvPass();

mlir::LogicalResult serializeSpirvModule(mlir::ModuleOp module,
                                         llvm::SmallVectorImpl<uint32_t>& binary);

} // namespace tgvc
