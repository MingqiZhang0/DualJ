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


def DualJ_BindingType
    : DualJ_Type<"Binding", "binding"> {
  let summary = "Compiler-internal source binding identity handle";

  let description = [{
    Identifies one source-language binding inside DualJ compiler IR.

    This is not the runtime value stored in the binding and is not a
    ValueInstanceId. Value-instance identity remains analysis-internal.

    The parameter names the canonical DUJ-0003 MVM semantic type kind.
  }];

  let parameters =
      (ins StringRefParameter<"MVM semantic type kind">:$kind);

  let assemblyFormat = "`<` $kind `>`";
}

#endif // DUALJ_TYPES
