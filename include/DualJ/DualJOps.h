#ifndef DUALJ_DUALJOPS_H
#define DUALJ_DUALJOPS_H

#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"

#define GET_OP_CLASSES
#include "DualJ/DualJOps.h.inc"

#endif // DUALJ_DUALJOPS_H
