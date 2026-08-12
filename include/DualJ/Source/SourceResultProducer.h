#ifndef DUALJ_SOURCE_SOURCERESULTPRODUCER_H
#define DUALJ_SOURCE_SOURCERESULTPRODUCER_H

#include "DualJ/Semantics/FunctionResultEvidence.h"
#include "DualJ/Semantics/FunctionResultTypeChecking.h"
#include "DualJ/Source/SourceSyntax.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dualj::source {

enum class SourceResultOrigin : std::uint8_t {
  NormalTail,
  ExplicitReturn,
  ProvenDivergence,
};

enum class SourceDiagnosticKind : std::uint8_t {
  ReturnOutsideCallable,
  BreakOutsideLoop,
  ContinueOutsideLoop,
  MissingParameterType,
  InvalidParameterType,
  UnresolvedSourceType,
  UnsupportedSourceType,
  UnknownIdentifier,
  UnknownCallable,
  CallArgumentMismatch,
  InvalidOperandType,
  MixedExplicitReturnDiscard,
  MissingValueInDemandedIfBranch,
  DiscardForbidden,
  DiscardabilityUnknown,
  ResultTypeConflict,
  ExplicitResultTypeMismatch,
  InferenceUnavailableAllDiverging,
  InvalidBorrowedResultEscape,
  ConsumedParameterBorrowedResult,
  BorrowedResultLifetimeUnknown,
  ResultTransferUnavailable,
  AnalysisIncomplete,
};

struct SourceDiagnostic {
  SourceDiagnosticKind kind;
  SourceSpan span;
  std::string message;
  std::optional<SourceResultOrigin> resultOrigin = std::nullopt;
};

enum class SourceDiscardabilityDecision : std::uint8_t {
  Allowed,
  Forbidden,
  Unknown,
};

struct SourceDiscardQuery {
  semantics::FunctionResultValueType type;
  semantics::FunctionResultOwnership ownership;
  semantics::FunctionResultRelationKind relation;
  SourceSpan span;
};

class SourceDiscardabilityAuthority {
public:
  virtual ~SourceDiscardabilityAuthority() = default;

  [[nodiscard]] virtual SourceDiscardabilityDecision
  query(const SourceDiscardQuery& query) const = 0;
};

// The production fallback is deliberately conservative. Embedders must
// provide real obligation authority before discard is accepted.
class ConservativeSourceDiscardabilityAuthority final
    : public SourceDiscardabilityAuthority {
public:
  [[nodiscard]] SourceDiscardabilityDecision
  query(const SourceDiscardQuery&) const override {
    return SourceDiscardabilityDecision::Unknown;
  }
};

enum class SourceExternalCompletionKind : std::uint8_t {
  Normal,
  Diverges,
};

enum class SourceExternalRelationKind : std::uint8_t {
  SemanticallyIndependent,
  SameValueAsArgument,
  ViewOfArgument,
  BorrowedLocal,
  BorrowedUnknown,
};

enum class SourceExternalOwnedTransferKind : std::uint8_t {
  Copy,
  Move,
};

struct SourceExternalResultSemantic {
  SourceExternalCompletionKind completion;
  std::optional<semantics::FunctionResultValueType> type;
  std::optional<semantics::FunctionResultOwnership> ownership;
  SourceExternalRelationKind relation;
  std::optional<std::size_t> argumentIndex;
  std::optional<SourceExternalOwnedTransferKind> ownedTransfer;

  [[nodiscard]] static SourceExternalResultSemantic normal(
      semantics::FunctionResultValueType type,
      semantics::FunctionResultOwnership ownership,
      SourceExternalRelationKind relation =
          SourceExternalRelationKind::SemanticallyIndependent,
      std::optional<std::size_t> argumentIndex = std::nullopt,
      std::optional<SourceExternalOwnedTransferKind> ownedTransfer =
          std::nullopt);

  [[nodiscard]] static SourceExternalResultSemantic diverges();
};

struct SourceKnownCallable {
  std::string name;
  std::vector<semantics::FunctionResultValueType> parameterTypes;
  SourceExternalResultSemantic result;
};

struct SourceSemanticAuthorities {
  std::span<const SourceKnownCallable> callables;
  const SourceDiscardabilityAuthority& discardability;
};

struct SourceResultObservation {
  SourceResultOrigin origin;
  SourceSpan span;
  semantics::FunctionResultExitObservation step230;
};

struct SourceCallableDiscipline {
  bool usesExplicitReturn = false;
  bool usesExplicitDiscard = false;
};

struct SourceFunctionResultAnalysis {
  std::string name;
  SourceSpan span;
  SourceCallableDiscipline discipline;
  semantics::FunctionResultExpectation expectation;
  semantics::FunctionExitCoverage coverage;
  std::vector<SourceResultObservation> observations;
  std::optional<semantics::FunctionResultEvidence> evidence;
  std::optional<semantics::FunctionResultExpectationCheck> expectationCheck;
  std::vector<SourceDiagnostic> diagnostics;
};

struct SourceProgramResultAnalysis {
  std::vector<SourceSyntaxDiagnostic> syntaxDiagnostics;
  std::vector<SourceDiagnostic> programDiagnostics;
  // Preorder by callable declaration; nested callables are independent entries.
  std::vector<SourceFunctionResultAnalysis> functions;

  [[nodiscard]] bool successful() const;
};

[[nodiscard]] SourceProgramResultAnalysis analyzeDualJSourceResults(
    std::string_view source,
    const SourceSemanticAuthorities& authorities);

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCERESULTPRODUCER_H
