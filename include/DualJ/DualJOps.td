#ifndef DUALJ_OPS
#define DUALJ_OPS

include "DualJ/DualJTypes.td"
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


def DualJ_GuardDistinctBackingStorageOp
    : DualJ_Op<"guard.distinct_backing_storage", [Pure]> {

  let summary =
      "Produces a runtime backing-storage test and its guard certificate";

  let description = [{
    Trusted DualJ guard producer for the distinct-backing-storage predicate.

    The `pass` result is an ordinary runtime i1.

    The `cert` result is compiler evidence describing which guard schema
    produced that runtime test. The certificate does not itself prove that
    the runtime predicate passed and does not authorize backend assumptions.

    A valid result certificate must have kind
    "distinct_backing_storage".
  }];

  let arguments = (ins
    AnyMemRef:$lhs,
    AnyMemRef:$rhs
  );

  let results = (outs
    I1:$pass,
    DualJ_GuardCertType:$cert
  );

  let assemblyFormat = [{
    $lhs `,` $rhs attr-dict
    `:` type($lhs) `,` type($rhs)
    `->` type($cert)
  }];

  let hasVerifier = 1;
}

#endif // DUALJ_OPS
