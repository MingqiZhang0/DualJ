#include "DualJ/Source/StandardHostCallables.h"

#include "DualJ/Semantics/CanonicalCallableContract.h"

namespace dualj::source {

ExternalCallableId printlnIntExternalCallableId() {
  return ExternalCallableId{kPrintlnIntExternalCallableValue};
}

SourceCanonicalCallableDeclaration
printlnIntCanonicalCallableDeclaration() {
  return SourceCanonicalCallableDeclaration{
      printlnIntExternalCallableId(),
      std::string{kPrintlnIntSpelling},
      semantics::CanonicalCallableContract{
          {semantics::FunctionResultValueType::mvm(
               semantics::SemanticType::builtin(
                   semantics::BuiltinTypeKind::Int64))},
          semantics::FunctionResultValueType::unit(),
          {semantics::ParameterContract{
              semantics::ContractParameterIndex{0},
              semantics::BoundaryOwnership::CallerRetains,
              semantics::AccessPermission::Read,
              semantics::ShapePermission::ShapeStable,
              semantics::StoragePermission::StorageStable}},
          semantics::ResultContract{
              semantics::ResultOwnership::Owned,
              semantics::ResultRelation::semanticallyIndependent()},
          {},
          {},
          {},
          semantics::ObservableSemantics{
              semantics::IoPermission::MayIO,
              semantics::PanicPermission::NoPanic,
              semantics::NumericContract::Strict},
          semantics::CallableCompletion::NormalOnly,
          std::nullopt}};
}

ExternalCallableId printlnExternalCallableId() {
  return ExternalCallableId{kPrintlnExternalCallableValue};
}

SourceCanonicalCallableDeclaration
printlnCanonicalCallableDeclaration() {
  return SourceCanonicalCallableDeclaration{
      printlnExternalCallableId(),
      std::string{kPrintlnSpelling},
      semantics::CanonicalCallableContract{
          {semantics::FunctionResultValueType::mvm(
               semantics::SemanticType::builtin(
                   semantics::BuiltinTypeKind::String))},
          semantics::FunctionResultValueType::unit(),
          {semantics::ParameterContract{
              semantics::ContractParameterIndex{0},
              semantics::BoundaryOwnership::CallerRetains,
              semantics::AccessPermission::Read,
              semantics::ShapePermission::ShapeStable,
              semantics::StoragePermission::StorageStable}},
          semantics::ResultContract{
              semantics::ResultOwnership::Owned,
              semantics::ResultRelation::semanticallyIndependent()},
          {},
          {},
          {},
          semantics::ObservableSemantics{
              semantics::IoPermission::MayIO,
              semantics::PanicPermission::NoPanic,
              semantics::NumericContract::Strict},
          semantics::CallableCompletion::NormalOnly,
          std::nullopt}};
}

std::vector<SourceCanonicalCallableDeclaration>
standardHostCallableDeclarations() {
  std::vector<SourceCanonicalCallableDeclaration> declarations;
  declarations.push_back(printlnIntCanonicalCallableDeclaration());
  declarations.push_back(printlnCanonicalCallableDeclaration());
  return declarations;
}

} // namespace dualj::source
