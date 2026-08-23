#include "DualJ/Runtime/ExactValueConstruction.h"

namespace dualj::runtime {

std::atomic<std::size_t> ExactAlgebraicPayload::liveInstances_{0};

ExactAlgebraicPayload::ExactAlgebraicPayload(
    ExactAlgebraicValue value, ExactRealClassification classificationRecord)
    : value_(std::move(value)), record_(classificationRecord) {
  liveInstances_.fetch_add(1);
}

ExactAlgebraicPayload::~ExactAlgebraicPayload() {
  liveInstances_.fetch_sub(1);
}

std::shared_ptr<const ExactAlgebraicPayload>
ExactAlgebraicPayload::create(ExactAlgebraicValue value,
                              ExactRealClassification classificationRecord) {
  // std::make_shared cannot be used here: the constructor is private by
  // design (authority closure). The allocation goes through the same
  // shared ownership model either way.
  return std::shared_ptr<const ExactAlgebraicPayload>(
      new ExactAlgebraicPayload(std::move(value), classificationRecord));
}

ExactValueConstructionResult
constructExactRealValue(RuntimeValueStore &store,
                        const ExactAlgebraicValue &candidate) {
  // Exact, transient evidence. Realness is mandatory: a non-real
  // algebraic candidate belongs to NEITHER DualJ Rational nor DualJ
  // Irrational and can never be minted.
  const auto classification = classifyExactAlgebraic(candidate);
  if (classification == ExactRealClassification::NonReal)
    return ExactValueConstructionResult{
        ExactValueConstructionStatus::NonRealCandidate, std::nullopt,
        std::nullopt};

  const auto semanticClass =
      classification == ExactRealClassification::Rational
          ? semantics::SemanticType::builtin(
                semantics::BuiltinTypeKind::Rational)
          : semantics::SemanticType::builtin(
                semantics::BuiltinTypeKind::Irrational);

  // The semantic class is fixed BEFORE the ValueInstance exists; the
  // store re-validates the claim against the payload record at mint
  // (fail-closed). No post-hoc mutation is possible. mintExactReal is
  // private to the store: this authority is its only caller.
  const auto instance = store.mintExactReal(
      semanticClass,
      ExactAlgebraicPayload::create(candidate, classification));
  if (!instance.has_value())
    return ExactValueConstructionResult{
        ExactValueConstructionStatus::StoreRejected, std::nullopt,
        std::nullopt};
  return ExactValueConstructionResult{
      ExactValueConstructionStatus::Constructed, semanticClass, *instance};
}

ExactForkCommitResult commitExactForkOutcome(
    RuntimeValueStore &store, const ExactAlgebraicValue &candidate,
    const semantics::NumericBinaryOperationVerdict &authorized) {
  // Static contract validation FIRST: the evidenced branch must belong
  // to the verdict the static NumericClassificationAuthority produced.
  const auto commit = commitExactBranch(candidate, authorized);
  switch (commit.status) {
  case ExactBranchCommitStatus::NonRealCandidate:
    return ExactForkCommitResult{ExactForkCommitStatus::NonRealCandidate,
                                 std::nullopt, std::nullopt};
  case ExactBranchCommitStatus::EvidenceOutsideAuthority:
    return ExactForkCommitResult{
        ExactForkCommitStatus::EvidenceOutsideAuthority, std::nullopt,
        std::nullopt};
  case ExactBranchCommitStatus::Committed:
    break;
  }

  // The branch is authorized; construct the ValueInstance with that
  // final semantic identity and publish it.
  const auto construction = constructExactRealValue(store, candidate);
  if (construction.status != ExactValueConstructionStatus::Constructed)
    return ExactForkCommitResult{ExactForkCommitStatus::StoreRejected,
                                 std::nullopt, std::nullopt};
  return ExactForkCommitResult{ExactForkCommitStatus::Committed,
                               construction.semanticClass,
                               construction.instance};
}

} // namespace dualj::runtime
