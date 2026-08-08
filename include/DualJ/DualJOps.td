#ifndef DUALJ_OPS
#define DUALJ_OPS

include "DualJ/DualJDialect.td"
include "mlir/IR/CommonTypeConstraints.td"
include "mlir/Interfaces/SideEffectInterfaces.td"

def DualJ_RuntimeDistinctBackingStorageOp
    : DualJ_Op<"runtime.distinct_backing_storage", [Pure]> {

  let summary = "Tests whether two memrefs have distinct backing storage";

  let description = [{
    Runtime guard primitive for DualJ safe specialization.

    The boolean result is runtime data only. It is not a proof token and does
    not, by itself, authorize no-alias or separate-storage assumptions.

    The initial MVM lowering will compare the backing allocation roots of the
    two memrefs.
  }];

  let arguments = (ins
    AnyMemRef:$lhs,
    AnyMemRef:$rhs
  );

  let results = (outs
    I1:$pass
  );

  let assemblyFormat = [{
    $lhs `,` $rhs attr-dict `:` type($lhs) `,` type($rhs)
  }];
}

#endif // DUALJ_OPS
