#ifndef DUALJ_TYPES
#define DUALJ_TYPES

include "mlir/IR/AttrTypeBase.td"
include "DualJ/DualJDialect.td"

class DualJ_Type<string name, string typeMnemonic,
                 list<Trait> traits = []>
    : TypeDef<DualJ_Dialect, name, traits> {
  let mnemonic = typeMnemonic;
}

def DualJ_GuardCertType
    : DualJ_Type<"GuardCert", "guard_cert"> {
  let summary = "Compile-time guard certificate";

  let description = [{
    A compiler-only certificate associated with a specific guard kind.

    A GuardCert is not a runtime boolean and is not, by itself, an
    authorization to emit backend assumptions or optimization facts.
  }];

  let parameters =
      (ins StringRefParameter<"guard kind">:$kind);

  let assemblyFormat = "`<` $kind `>`";
}

#endif // DUALJ_TYPES
