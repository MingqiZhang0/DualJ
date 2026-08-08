#ifndef DUALJ_DIALECT
#define DUALJ_DIALECT

include "mlir/IR/OpBase.td"

def DualJ_Dialect : Dialect {
  let name = "duj";
  let summary = "DualJ compiler-internal dialect";

  let description = [{
    Compiler-internal IR used by DualJ for verified execution planning,
    runtime guards, proof-carrying specialization, and lowering.

    This dialect is not the DualJ source language itself.
  }];

  let cppNamespace = "::mlir::duj";

  let useDefaultTypePrinterParser = 1;

  let extraClassDeclaration = [{
    void registerTypes();
  }];
}

class DualJ_Op<string mnemonic, list<Trait> traits = []>
    : Op<DualJ_Dialect, mnemonic, traits>;

#endif // DUALJ_DIALECT
