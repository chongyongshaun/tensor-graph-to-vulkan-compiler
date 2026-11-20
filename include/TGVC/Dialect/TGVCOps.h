#ifndef TGVC_DIALECT_TGVCOPS_H
#define TGVC_DIALECT_TGVCOPS_H

#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCTypes.h"

#include "mlir/Bytecode/BytecodeOpInterface.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/IR/OpImplementation.h"
#include "mlir/Interfaces/InferTypeOpInterface.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"

#define GET_OP_CLASSES
#include "TGVCOps.h.inc"

#endif // TGVC_DIALECT_TGVCOPS_H
