#include "DualJ/Source/StandardHostCallables.h"

namespace dualj::source {

std::vector<SourceCanonicalCallableDeclaration>
standardHostCallableDeclarations() {
  // Gate B.1: the standard host-callable set is EMPTY. The historical
  // v0.0.1 output callables (println_int, println(String)) are retired;
  // program output goes through the compiler-owned print/println
  // intrinsics (DualJ/Source/OutputIntrinsics.h). Their external
  // identities (1 and 2) remain permanently reserved.
  return {};
}

} // namespace dualj::source
