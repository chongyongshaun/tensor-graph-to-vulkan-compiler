// Operations of the TGVC dialect.
//
// The MVP matrix from docs/SCOPE.md is expressed as types in the ODS: every
// elementwise operation requires its operands and result to share one type, so
// "same shape, no broadcasting" is enforced by the IR verifier rather than by
// remembering to check it.
include "mlir/IR/OpBase.td"
include "mlir/Interfaces/InferTypeOpInterface.td"
include "mlir/Interfaces/SideEffectInterfaces.td"

def TGVC_Dialect : Dialect {
  let name = "tgvc";
  let cppNamespace = "::tgvc";
  let summary = "Tensor graph to Vulkan compiler dialect";
  let description = [{
    Canonical IR of the TGVC compiler. Values are `!tgvc.tensor` types, which
    carry a static shape of rank 1 to 4 and an f32 element type.
  }];
  let useDefaultTypePrinterParser = 0;
}

class TGVC_Op<string mnemonic, list<Trait> traits = []>
    : Op<TGVC_Dialect, mnemonic, traits>;

// The dialect's tensor type. The builtin `AnyTensor` constraint only accepts
// builtin tensor types, so the constraint is spelled out here.
def TGVC_Tensor : Type<CPred<"::mlir::isa<::tgvc::TensorType>($_self)">,
                       "a !tgvc.tensor value">;

def TGVC_ConstantOp : TGVC_Op<"constant", [Pure]> {
  let summary = "a constant tensor value";
  let arguments = (ins ElementsAttr:$value);
  let results = (outs TGVC_Tensor:$result);
  // The literal carries its own type and the result type is that type, so a
  // `tgvc.constant` cannot disagree with the value it holds.
  let hasCustomAssemblyFormat = 1;
  let hasVerifier = 1;
}

class TGVC_ElementwiseBinaryOp<string mnemonic>
    : TGVC_Op<mnemonic, [Pure, Commutative, SameOperandsAndResultType]> {
  let arguments = (ins TGVC_Tensor:$lhs, TGVC_Tensor:$rhs);
  let results = (outs TGVC_Tensor:$result);
  let assemblyFormat = "$lhs `,` $rhs attr-dict `:` type($lhs)";
  let hasCanonicalizer = 1;
}

def TGVC_AddOp : TGVC_ElementwiseBinaryOp<"add"> {
  let summary = "elementwise addition";
}

def TGVC_MulOp : TGVC_ElementwiseBinaryOp<"mul"> {
  let summary = "elementwise multiplication";
}

def TGVC_ReluOp : TGVC_Op<"relu", [Pure, SameOperandsAndResultType]> {
  let summary = "elementwise max(x, 0)";
  let arguments = (ins TGVC_Tensor:$input);
  let results = (outs TGVC_Tensor:$result);
  let assemblyFormat = "$input attr-dict `:` type($input)";
  let hasCanonicalizer = 1;
}
