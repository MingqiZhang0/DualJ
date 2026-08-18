#ifndef DUALJ_SOURCE_SOURCENOMINALCONSTRUCTION_H
#define DUALJ_SOURCE_SOURCENOMINALCONSTRUCTION_H

#include "DualJ/Semantics/AggregateConstructionSemantics.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceLexicalResolution.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/SourceSyntax.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dualj::source {

// ---------------------------------------------------------------------
// Phase 5B.1 — nominal-construction semantic front-end (the frozen
// Syntax Gate constitution, implemented).
//
// This layer turns SURFACE construction syntax into the semantic
// NominalConstruction representation:
//
//   source syntax S(a = exprA, b = exprB)   (NominalConstruction node)
//       -> nominal-head resolution          (this program's finalized
//                                            descriptor; no external
//                                            targetType)
//       -> field designator resolution      (source name -> authoritative
//                                            FieldId via the descriptor;
//                                            no external FieldId)
//       -> completeness validation          (every field exactly once,
//                                            declaration order, before
//                                            ANY evaluation)
//       -> zero-clause S() disambiguation   (callable-only -> Call;
//                                            nominal-only -> zero-field
//                                            construction; both ->
//                                            deterministic ambiguity;
//                                            no silent precedence)
//
// The resolver is a PURE function of (parse result, lexical result,
// program type context): no evaluator, no mint, no registry, no
// activation, no caller-supplied authority coordinates. Evaluation
// order, Copy/Move legality, and kernel invocation are Phase 5B.2
// responsibilities; this layer only establishes WHAT the source
// constructs.
// ---------------------------------------------------------------------

enum class SourceConstructionFailureKind : std::uint8_t {
  None = 0,
  AmbiguousHead,      // S(): head resolves to a callable AND a nominal
  UnknownNominalHead, // head is not a finalized nominal of this program
  UnknownField,
  DuplicateField,
  MissingField,
  OutOfOrderField,
  MalformedClauses,   // parser-level clause/expression shape mismatch
};

struct SourceConstructionDiagnostic {
  SourceConstructionFailureKind kind;
  SourceSpan span;
  std::string message;
  std::string fieldName;
};

// One resolved initializer clause. The authoritative semantic identity
// is the descriptor's FieldId; the spelling is retained for
// diagnostics only.
struct SourceNominalConstructionClause {
  semantics::FieldId field;
  std::string name;
  SourceSpan nameSpan;
  // Index into the syntax node's children: the owned RHS expression.
  std::size_t initializerIndex = 0;
};

// The semantic representation of one construction expression. `valid`
// means: target resolved, every field present exactly once in
// declaration order, and (for the clause form) the parser produced
// exactly one RHS per designator. Invalid entries carry the precise
// diagnostics; nothing was evaluated.
struct SourceNominalConstructionExpr {
  const SourceSyntaxNode *syntax = nullptr;
  const SourceNominalTypeDescriptor *target = nullptr;
  bool zeroFieldForm = false;
  bool valid = false;
  std::vector<SourceNominalConstructionClause> clauses;
  std::vector<SourceConstructionDiagnostic> diagnostics;
};

// The ONE shared downstream classification of a Call-shaped source
// node (Phase 5B.1-A). Downstream flow/result semantics must consume
// this classification instead of re-deriving the frozen S() rule.
enum class SourceCallLikeClassification : std::uint8_t {
  // Not a construction at this node: the ordinary call path owns it
  // (including its existing unresolved-call behavior).
  OrdinaryOrUnresolvedCall,
  // A zero-field nominal construction (valid or field-incomplete).
  ZeroFieldConstruction,
  // The frozen ambiguity: callable AND nominal both resolve. Call
  // semantics must NOT run.
  Ambiguous,
};

struct SourceNominalConstructionResolution {
  // Source order (pre-order over roots), one entry per construction
  // expression (clause form and disambiguated zero-clause form).
  std::vector<SourceNominalConstructionExpr> constructions;
  // Program-level diagnostics that do not attach to a construction
  // entry (e.g. the S() ambiguity).
  std::vector<SourceConstructionDiagnostic> diagnostics;
  // Call-shaped nodes classified Ambiguous (span-independent lookup).
  std::vector<const SourceSyntaxNode *> ambiguousCalls;

  [[nodiscard]] const SourceNominalConstructionExpr *
  findConstruction(const SourceSyntaxNode *syntax) const;

  // The authoritative classification of a Call-shaped node. Meaningful
  // for zero-argument Call nodes (the frozen S() surface); the clause
  // form has its own SourceSyntaxKind and is not classified here.
  [[nodiscard]] SourceCallLikeClassification
  classifyCallLike(const SourceSyntaxNode &node) const;
};

[[nodiscard]] SourceNominalConstructionResolution
resolveSourceNominalConstructions(const SourceParseResult &parsed,
                                  const SourceLexicalResolutionResult &lexical,
                                  const SourceProgramTypeContext &typeContext);

// ---------------------------------------------------------------------
// Phase 5B.2 — the EXECUTION record of one real source construction,
// produced by the evaluator (never an input). The frozen Phase 5A
// state machine owns the activation list. Phase 5B.2-R adds the
// finalization/publication evidence: field records capture the phase
// AT activation time (always Constructing — deferred parent identity),
// the finalization record proves CompleteUnpublished was reached
// (validated, UNAPPLIED), and the publication record proves the parent
// ValueInstance was born at atomic publication. These records are
// audit evidence only; ordinary expression consumers receive the
// ordinary TypedValue, never this record.
// ---------------------------------------------------------------------

struct SourceConstructionFieldExecution {
  semantics::FieldId field;
  std::string name; // source spelling, diagnostics only
  bool supported = false;      // RHS category is Binding-source
  bool activated = false;      // frozen 5A activation applied
  // Structured-control analysis can prove a current lexical binding value
  // without selecting one path-dependent ValueInstanceId. This is execution
  // evidence for that existing abstract lane, not a concrete activation and
  // never a synthetic frame binding.
  bool flowBacked = false;
  std::optional<semantics::BindingId> sourceBinding{};
  std::optional<semantics::AssignmentMode> mode{};
  std::optional<semantics::ValueInstanceId> sourceValue{}; // derived concrete
  std::optional<semantics::ValueInstanceId> child{};
  std::string failure{}; // empty on success
  // CF-R1 evidence: the construction phase while THIS field executed.
  // Activated fields are always Constructing — no parent identity
  // exists during field evaluation/activation.
  semantics::AggregateConstructionPhase phase =
      semantics::AggregateConstructionPhase::Constructing;
};

// Finalization-barrier evidence: CompleteUnpublished was reached for
// real (validated, UNAPPLIED). The candidate is finalization-local:
// not a reservation, not registry-visible, granting no authority.
struct SourceConstructionFinalizationEvidence {
  bool reached = false;           // barrier entered
  bool completeUnpublished = false; // proposal validated
  std::optional<semantics::AggregateConstructionPhase> phase;
  std::optional<semantics::ValueInstanceId> parentCandidate;
  std::optional<semantics::AggregateValueRecord> prospectiveGraph;
};

// Atomic-publication evidence: parent V exists only after this point.
// The temporary carrier is the evaluator-owned synthetic non-lexical
// BindingId (representation firewall; Step-233 technical debt) — never
// a lexical binding, never the construction StagingId.
struct SourceConstructionPublicationEvidence {
  bool published = false;
  std::optional<semantics::ValueInstanceId> parentValue;
  std::optional<semantics::BindingId> temporaryCarrier;
  bool parentCleanupObligationCreated = false;
};

struct SourceNominalConstructionExecution {
  const SourceSyntaxNode *syntax = nullptr;
  const SourceNominalTypeDescriptor *target = nullptr;
  semantics::StagingId staging{0}; // evaluator-owned
  bool zeroFieldForm = false;
  bool supported = false;     // every clause Binding-source (or zero)
  bool stagedComplete = false; // all activations applied (pre-finalization)
  // The construction was validated through the canonical abstract flow lane.
  // No concrete child or parent identity is fabricated in this mode.
  bool flowBackedComplete = false;
  std::optional<semantics::AggregateConstructionState> state;
  std::vector<SourceConstructionFieldExecution> fields;
  SourceConstructionFinalizationEvidence finalization;
  SourceConstructionPublicationEvidence publication;
};

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCENOMINALCONSTRUCTION_H
