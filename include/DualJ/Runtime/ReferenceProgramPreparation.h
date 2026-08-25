#ifndef DUALJ_RUNTIME_REFERENCEPROGRAMPREPARATION_H
#define DUALJ_RUNTIME_REFERENCEPROGRAMPREPARATION_H

#include "DualJ/Runtime/ReferenceRuntimeValue.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Semantics/NumericClassificationAuthority.h"
#include "DualJ/Source/SourceProgramReadiness.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dualj::runtime {
using namespace dualj::source;

// ---------------------------------------------------------------------
// Step 240-A executable preparation.
//
// ReferenceProgramPreparation is the immutable, semantically-annotated
// executable projection of ONE SourceProgramSemanticAnalysis. It binds
// the analysis provenance (ProgramAnalysisInstanceId) and projects the
// analysis's ALREADY-PROVEN facts into execution-friendly forms:
//
//   - CallableSymbolId -> PreparedReferenceCallable (dense slots,
//     resolved callee identities, typed primitive operations, prepared
//     control structure, Copy/Move transfer decisions, result transfer /
//     staging facts, authoritative TypeSemantics);
//   - per callable, either a prepared callable or an
//     UnsupportedCallable with a TYPED reason;
//   - nominal Struct descriptors with FieldId -> dense field-slot
//     projection (never source spelling, never offsets).
//
// Preparation PROJECTS authoritative facts. It never infers source
// semantics, never re-runs type checking, never re-runs AFRESH, never
// builds contracts, and never changes TypeSemantics. The authority
// chain is: .duj source -> analysis -> preparation -> readiness ->
// execution.
//
// Availability answers are per-callable and NON-transitive: reachability
// remains Step 238's authority, so an unreachable unsupported callable
// never blocks an otherwise supported entry.
// ---------------------------------------------------------------------

// Typed unsupported reasons (Step 240 section 6). Exact naming follows
// repository enum conventions.
enum class ReferenceUnsupportedReasonKind : std::uint8_t {
  UnsupportedRuntimeType,
  UnsupportedPrimitiveOperation,
  UnsupportedControlForm,
  UnsupportedIterationProtocol,
  ExternalBindingUnavailable,
  UnsupportedRuntimeStruct,
  UnsupportedRuntimeOwnershipForm,
};

struct UnsupportedCallable {
  CallableSymbolId symbol{0};
  std::string name;
  ReferenceUnsupportedReasonKind reason =
      ReferenceUnsupportedReasonKind::UnsupportedControlForm;
  std::string detail;

  [[nodiscard]] static constexpr std::string_view
  reasonName(ReferenceUnsupportedReasonKind reason) {
    switch (reason) {
    case ReferenceUnsupportedReasonKind::UnsupportedRuntimeType:
      return "UnsupportedRuntimeType";
    case ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation:
      return "UnsupportedPrimitiveOperation";
    case ReferenceUnsupportedReasonKind::UnsupportedControlForm:
      return "UnsupportedControlForm";
    case ReferenceUnsupportedReasonKind::UnsupportedIterationProtocol:
      return "UnsupportedIterationProtocol";
    case ReferenceUnsupportedReasonKind::ExternalBindingUnavailable:
      return "ExternalBindingUnavailable";
    case ReferenceUnsupportedReasonKind::UnsupportedRuntimeStruct:
      return "UnsupportedRuntimeStruct";
    case ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm:
      return "UnsupportedRuntimeOwnershipForm";
    }
    return "UnsupportedRuntimeType";
  }
};

// Typed primitive operations of the frozen Step-240 subset. The operation
// KIND and its operand type are both preparation facts; the runtime
// dispatches on them and never re-derives them from spelling.
enum class ReferenceBinaryOpKind : std::uint8_t {
  Add,
  Subtract,
  Multiply,
  Divide,     // Float64 only; Int64 / is UnsupportedPrimitiveOperation
  Less,       // Int64 / Float64 only; Bool < is UnsupportedPrimitiveOperation
  LessEqual,  // Int64 / Float64 only
  Greater,    // Int64 / Float64 only
  GreaterEqual,
  Equal,
  NotEqual,
};

// Immutable prepared expression. 'type' is the ordinary-value projection
// (Unit, or Mvm(SemanticType)); it is absent for an unresolved nontrivial
// result call, whose sole authority is resultAlternatives. 'semantics' is the
// authoritative TypeSemantics for Mvm types (absent for Unit). The
// variant payloads never re-encode semantic facts: transfer decisions,
// callee identities, and field slots all arrive from the analysis.
struct ReferencePreparedExpression {
  std::optional<semantics::FunctionResultValueType> type;
  std::optional<semantics::TypeSemantics> semantics;

  enum class Kind : std::uint8_t {
    Literal,
    StringLiteral,
    Read,
    Unary,
    Binary,
    Call,
    Try,
    Construct,
    FieldRead,
    Unit,
    ExactSqrt,
    Print,
    InterpolatedString,
    Approx,
    // Gate G dedicated stable-binding typestate intrinsics. These observe a
    // slot without executing a Read expression.
    TypeObservation,
    TypePredicate,
  };
  Kind kind = Kind::Unit;

  // Literal
  RuntimeScalarPayload literalPayload{};

  // StringLiteral: the ALREADY-decoded, UTF-8-validated payload bytes.
  // The executor never re-parses source spelling; it mints one fresh
  // owned String runtime value per evaluation of this expression.
  std::string stringPayload;

  // Read
  std::size_t readSlot = 0;

  // TypeObservation / TypePredicate
  std::size_t observeSlot = 0;
  std::optional<semantics::DeclaredExactClassDomain> observationDomain;
  std::optional<semantics::TypePattern> typePattern;

  // Unary
  std::unique_ptr<ReferencePreparedExpression> unaryOperand;

  // Binary
  ReferenceBinaryOpKind binaryOp = ReferenceBinaryOpKind::Add;
  std::unique_ptr<ReferencePreparedExpression> binaryLhs;
  std::unique_ptr<ReferencePreparedExpression> binaryRhs;
  // Exact classification-class arithmetic (N1.4, backend-ON only): the
  // STATIC verdict of the compiler-owned NumericClassificationAuthority
  // for this operation. Ordinary rows mint an ordinary result; fork
  // rows select their branch from exact runtime evidence validated
  // against this verdict. The static authority never follows runtime
  // evidence; evidence must match this verdict.
  std::optional<semantics::NumericBinaryOperationVerdict> exactVerdict;

  // ExactSqrt (N1.4): the radicand is a preparation fact — the argument
  // is a nonnegative Int64 literal by the construction contract. The
  // result class (Rational iff perfect square) is the statically
  // committed 'type'; runtime execution must reproduce it exactly.
  std::int64_t exactSqrtRadicand = 0;

  // Print (N2 Gate B): the compiler-owned output intrinsic. The single
  // argument lives in callArguments (one entry, CallerRetains); the
  // executor renders it through the ONE Presentation Authority and
  // writes the text to the program-output sink. printAppendsNewline is
  // the ONLY print/println difference: println appends exactly one LF
  // after the presentation. The argument's printable type is a
  // preparation fact; presentation never re-decides it.
  bool printAppendsNewline = false;

  // Approx (Approximation Gate): the compiler-owned approx.float32 /
  // approx.float64 intrinsic. The single exact-domain argument lives in
  // callArguments (one entry, CallerRetains — approximation OBSERVES the
  // source value); the destination type is 'type' (Float32/Float64),
  // statically committed.
  // (No extra payload: kind + argument + type carry everything.)

  // InterpolatedString (N2 Gate C): decoded literal segments
  // (holes.size() + 1 entries; segment i precedes hole i) and the
  // prepared hole expressions in source order. The executor assembles
  // the complete String in memory through the ONE Presentation
  // Authority, then mints ONE ordinary runtime String — interpolation
  // never touches the output sink directly.
  std::vector<std::string> stringSegments;
  std::vector<std::unique_ptr<ReferencePreparedExpression>> holes;

  // Call
  CallableSymbolId callee{0};
  // Present exactly for calls to host-bound EXTERNAL callables
  // (pre-publish 0.0.1 host callable execution). When present, the
  // executor resolves the binding from the preparation; internal
  // calls leave this empty.
  std::optional<ExternalCallableId> externalCallee;
  std::vector<std::pair<std::unique_ptr<ReferencePreparedExpression>,
                        semantics::BoundaryOwnership>>
      callArguments; // prepared transfer per parameter (contract authority)
  std::optional<semantics::FunctionResultTransferMode> resultTransfer;
  std::optional<std::uint32_t> sameValueParameter;
  // Nontrivial closed completion protocol. Empty for ordinary -> A calls.
  // Semantic identity is payload type + role; no physical tag is exposed.
  std::vector<semantics::FunctionResultAlternative> resultAlternatives;

  // Try
  std::unique_ptr<ReferencePreparedExpression> tryOperand;

  // Construct
  std::size_t structIndex = 0;
  std::vector<std::unique_ptr<ReferencePreparedExpression>> constructFields;

  // FieldRead
  std::unique_ptr<ReferencePreparedExpression> fieldBase;
  std::vector<std::size_t> fieldSegments; // dense field-slot indices per
                                          // owner struct, outer to inner
};

// While only: one loop-local declaration of the loop's OWN body. The
// slot is discharged by the executor at the loop back-edge and break
// exit (retired-if-present, then Empty) so every body execution
// re-declares into an Empty slot. Projected from the prepared body's
// declaration statements (the lexical declaration records are the
// authoritative fact); never inferred by the executor. Nested loops'
// bodies and header initializers are NOT included: each loop owns its
// own back-edge discharge authority.
struct ReferencePreparedLoopLocal {
  std::size_t slot = 0;
  semantics::TypeSemantics semantics{};
};

// Immutable prepared statement. A statement produces a value: expressions
// produce their value; Assign/Discard/While produce Unit; If produces the
// taken branch's value (Unit when the branch is absent); Return/Break/
// Continue transfer control. The function result is the last produced
// value on normal completion (or the explicitly returned value).
struct ReferencePreparedResultCase;

struct ReferencePreparedStatement {
  enum class Kind : std::uint8_t {
    Sequence,
    Expression,
    Assign,
    Discard,
    If,
    While,
    Return,
    Break,
    Continue,
    ResultHandler,
    // TYPE-FIRST 0.0.1 mutation sugar. Both are statement-only Unit
    // producers over ONE resolved initialized assignable binding slot.
    // The operator kind / operand / delta are preparation facts; the
    // executor never re-infers them from source spelling.
    CompoundAssign,
    Increment,
  };
  Kind kind = Kind::Sequence;

  // Sequence / If-then / If-else / While-body
  std::vector<ReferencePreparedStatement> statements;
  // C-1 closeout: a Sequence carrying the `discard ... end` BLOCK form
  // (prepared as a Sequence of its inner statements) discards its final
  // produced value and completes as Unit on normal completion - exactly
  // the discard-construct semantics; abrupt flows (Return/Break/Continue)
  // from inside the block still propagate. Only preparation sets this;
  // it is never inferred by the executor.
  bool discardTail = false;
  // Expression / Discard / Assign-RHS / Return-value
  std::unique_ptr<ReferencePreparedExpression> expression;
  // If condition / While condition
  std::unique_ptr<ReferencePreparedExpression> condition;
  std::optional<std::vector<ReferencePreparedStatement>> elseStatements;

  // Assign / CompoundAssign / Increment
  std::size_t slot = 0;
  bool introducesBinding = false;
  semantics::TypeSemantics slotSemantics{};
  // Gate D (Assign only): present IFF the destination slot belongs to a
  // persistent exact-classification binding. The declared domain is then
  // the assignment-compatibility authority; slotType holds only the
  // canonical first member as a preparation key and must not be
  // consulted as the slot's value-type authority.
  std::optional<semantics::DeclaredExactClassDomain> slotDeclaredDomain;
  // The authoritative fixed type of the mutated slot. A preparation
  // fact: the executor mints the write-back scalar from it and never
  // re-derives the type from the runtime payload.
  semantics::SemanticType slotType =
      semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Int64);
  // CompoundAssign: the frozen underlying operator kind (Add/Subtract/
  // Multiply/Divide) and the prepared RHS operand (expression). The
  // Int64 Divide case fails preparation as UnsupportedPrimitiveOperation,
  // so `dualj check` stays OK while `dualj run` reports NotExecutable.
  ReferenceBinaryOpKind compoundOp = ReferenceBinaryOpKind::Add;
  // Increment: signed unit delta (+1 for `++`, -1 for `--`).
  std::int32_t incrementDelta = 1;

  // While / Break / Continue: prepared loop target identity
  std::size_t loopId = 0;
  // While only: the optional one-time header initializer of the
  // two-clause form (`while i = 0; i < 10`). Prepared as an ordinary
  // statement (Assign); executed ONCE before the first condition
  // evaluation and never on the loop back-edge. Empty for the
  // ordinary single-clause while.
  std::unique_ptr<ReferencePreparedStatement> loopInitializer;
  // While only: the loop-local declaration slots of THIS loop's body,
  // dense and sorted. See ReferencePreparedLoopLocal.
  std::vector<ReferencePreparedLoopLocal> loopLocals;

  // ResultHandler: one call plus statically exhaustive exact cases.
  std::unique_ptr<ReferencePreparedExpression> resultInvocation;
  std::vector<std::unique_ptr<ReferencePreparedResultCase>> resultCases;
};

struct ReferencePreparedResultCase {
  semantics::FunctionResultAlternative alternative;
  std::optional<std::size_t> binderSlot;
  std::optional<semantics::TypeSemantics> binderSemantics;
  std::vector<ReferencePreparedStatement> statements;
};

// One prepared parameter: dense slot, authoritative type + semantics,
// and the canonical boundary ownership of this parameter.
struct ReferencePreparedParameter {
  std::size_t slot = 0;
  semantics::SemanticType type = semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Int64);
  semantics::TypeSemantics semantics{};
  semantics::BoundaryOwnership ownership =
      semantics::BoundaryOwnership::CallerRetains;
};

// One prepared callable. Fully immutable; holds every authoritative fact
// the executor needs. Never touches SourceSyntaxNode at runtime.
struct ReferencePreparedCallable {
  CallableSymbolId symbol{0};
  std::string name;
  bool nested = false;
  std::vector<ReferencePreparedParameter> parameters;
  std::size_t slotCount = 0;
  std::vector<semantics::SemanticType> slotTypes;
  std::vector<semantics::TypeSemantics> slotSemantics;
  std::vector<std::string> slotNames;
  // Gate D: parallel to slotTypes. slotDeclaredDomains[i] is present IFF
  // slot i belongs to a persistent exact-classification binding
  // (`Rational ? Irrational x`). This is the ONE authoritative
  // declared-domain fact of the slot; slotTypes[i] then holds only the
  // canonical first domain member (Rational) as a preparation key and
  // must never be consulted as the slot's value-type authority. The
  // active runtime class is always store.typeOf(current value).
  std::vector<std::optional<semantics::DeclaredExactClassDomain>>
      slotDeclaredDomains;
  ReferencePreparedStatement body;
  // Ordinary-result projection only. Both are nullopt for a nontrivial
  // result contract; resultAlternatives and resultAlternativeSemantics are
  // then the sole payload/transport authority.
  std::optional<semantics::FunctionResultValueType> resultType;
  std::optional<semantics::FunctionResultTransferMode> resultTransfer;
  std::optional<std::uint32_t> sameValueParameter; // SAME-V result parameter
  std::vector<semantics::FunctionResultAlternative> resultAlternatives;
  // Parallel to resultAlternatives. Unit has nullopt; material payloads carry
  // the authoritative builtin/nominal transport and cleanup semantics.
  std::vector<std::optional<semantics::TypeSemantics>>
      resultAlternativeSemantics;
};

// Prepared nominal struct descriptor: authoritative FieldIds projected to
// dense runtime field slots (declaration order). Runtime field storage
// indices are explicitly NOT source ABI offsets.
struct ReferencePreparedStructField {
  semantics::FieldId field;
  std::string name;
  semantics::SemanticType type = semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Int64);
  semantics::TypeSemantics semantics{};
  std::size_t slot = 0;
};

struct ReferencePreparedStruct {
  semantics::NominalTypeInstanceId instance;
  semantics::SemanticType type = semantics::SemanticType::builtin(
      semantics::BuiltinTypeKind::Int64);
  std::string name;
  std::vector<ReferencePreparedStructField> fields;

  [[nodiscard]] const ReferencePreparedStructField *
  findField(semantics::FieldId id) const {
    for (const auto &field : fields)
      if (field.field == id)
        return &field;
    return nullptr;
  }
};

// ---------------------------------------------------------------------------
// One host-runtime binding for an EXTERNAL callable. The binding joins a
// callable's ExternalCallableId to
// the host IMPLEMENTATION of the ONE executable v0 shape: (Int64) -> Unit
// or (String) -> Unit. The host function receives the validated runtime
// Int64 / length-aware String payload and performs the host-side effect;
// it never sees engine slots,
// identities, or frames.
//
// N1.5.1 second pass: a binding OBJECT is not an executable capability.
// The binding's own declaration copy is NOT contract authority — the
// canonical contract comes from the semantic-analysis lineage
// (SourceProgramSemanticAnalysis::externalDeclarations); preparation
// validates the binding against it by semantic equality, validates the
// executable adapter shape (arity, parameter type, CallerRetains, Unit
// result, the required callback present), and exposes only VALIDATED
// adapters as executable. Invalid or duplicate bindings are recorded as
// rejected and answer Unavailable.
// ---------------------------------------------------------------------------
struct ReferenceHostCallableBinding {
  SourceCanonicalCallableDeclaration declaration;
  // The executable v0 host shapes: (Int64) -> Unit and (String) -> Unit.
  // The String payload crosses the host boundary length-aware.
  std::function<void(std::int64_t)> int64ToUnit;
  std::function<void(std::string_view)> stringToUnit;
};

// One rejected host binding: the identity plus the mechanical reason the
// adapter is not executable. Audit evidence; never semantic authority.
struct ReferenceRejectedHostBinding {
  ExternalCallableId identity{0};
  std::string reason;
};

// Immutable prepared program. Construction is closed: only
// prepareReferenceProgram builds it. Deterministic: preparing the same
// analysis with the same host bindings yields structurally identical
// prepared programs.
class ReferenceProgramPreparation {
public:
  [[nodiscard]] ProgramAnalysisInstanceId analysisInstanceId() const {
    return analysisInstanceId_;
  }

  [[nodiscard]] const ReferencePreparedCallable *
  findCallable(CallableSymbolId symbol) const;

  [[nodiscard]] const UnsupportedCallable *
  findUnsupported(CallableSymbolId symbol) const;

  // The VALIDATED executable adapter for one external identity, or
  // nullptr. A submitted binding that failed mechanical validation
  // (shape, callback, contract mismatch, duplicate identity) is not
  // executable and is not returned here; it is audit-listed in
  // rejectedHostCallables().
  [[nodiscard]] const ReferenceHostCallableBinding *
  findHostCallable(ExternalCallableId identity) const;

  // The rejection reason for a submitted-but-invalid binding, or nullopt.
  [[nodiscard]] std::optional<std::string_view>
  rejectedHostCallableReason(ExternalCallableId identity) const;

  [[nodiscard]] const ReferencePreparedStruct *
  findStruct(semantics::SemanticType type) const;

  [[nodiscard]] const ReferencePreparedStruct *
  findStruct(semantics::NominalTypeInstanceId instance) const;

  [[nodiscard]] std::span<const ReferencePreparedCallable>
  callables() const {
    return callables_;
  }

  [[nodiscard]] std::span<const UnsupportedCallable>
  unsupported() const {
    return unsupported_;
  }

  [[nodiscard]] std::span<const ReferencePreparedStruct> structs() const {
    return structs_;
  }

  [[nodiscard]] std::span<const ReferenceHostCallableBinding>
  hostCallables() const {
    return hostCallables_;
  }

  [[nodiscard]] std::span<const ReferenceRejectedHostBinding>
  rejectedHostCallables() const {
    return rejectedHostCallables_;
  }

  // The program-output capability (N2 Gate B): the sink that
  // print/println execution writes presented text through. Non-owning;
  // the pointed-to sink must outlive preparation and execution. nullptr
  // when the embedding installed no output capability — in that case any
  // callable containing print/println was prepared Unsupported with
  // ExternalBindingUnavailable (capability honesty: Valid source is not
  // executable without the output capability).
  [[nodiscard]] RuntimeOutputSink *programOutput() const {
    return programOutput_;
  }

  [[nodiscard]] bool
  isSupported(CallableSymbolId symbol) const {
    return findCallable(symbol) != nullptr;
  }

private:
  friend ReferenceProgramPreparation prepareReferenceProgram(
      const SourceProgramSemanticAnalysis &analysis,
      std::span<const ReferenceHostCallableBinding> hostCallables,
      RuntimeOutputSink *programOutput);

  ProgramAnalysisInstanceId analysisInstanceId_;
  RuntimeOutputSink *programOutput_ = nullptr;
  std::vector<ReferencePreparedCallable> callables_;
  std::vector<UnsupportedCallable> unsupported_;
  std::vector<ReferencePreparedStruct> structs_;
  std::vector<ReferenceHostCallableBinding> hostCallables_;
  std::vector<ReferenceRejectedHostBinding> rejectedHostCallables_;
  std::map<std::uint64_t, std::size_t> callableIndex_;
  std::map<std::uint64_t, std::size_t> unsupportedIndex_;
  // Validated executable adapters only: identity -> index in
  // hostCallables_. Rejected bindings never appear here.
  std::map<std::uint64_t, std::size_t> hostCallableIndex_;
  std::map<std::pair<std::uint64_t, std::uint64_t>, std::size_t>
      structIndex_;
};

// Produces the immutable executable projection of one semantic analysis.
// Every callable either becomes a PreparedReferenceCallable or receives a
// typed UnsupportedCallable. External callables with a host runtime
// binding in `hostCallables` become executable host calls; external
// callables without a binding stay UnsupportedCallable with
// ExternalBindingUnavailable (the frozen Step 240 default when the
// span is empty). `programOutput` is the program-output capability for
// the compiler-owned print/println intrinsics (N2 Gate B): non-owning,
// must outlive the preparation and its execution; when nullptr, every
// callable containing print/println becomes UnsupportedCallable with
// ExternalBindingUnavailable. Deterministic and pure: no minting, no
// mutation, no re-analysis.
[[nodiscard]] ReferenceProgramPreparation prepareReferenceProgram(
    const SourceProgramSemanticAnalysis &analysis,
    std::span<const ReferenceHostCallableBinding> hostCallables = {},
    RuntimeOutputSink *programOutput = nullptr);

// The Step-238 execution-capability authority backed by a preparation:
// internal callables answer Supported iff prepared; external callables
// answer Supported iff the preparation carries a VALIDATED executable
// host adapter for them, Unavailable otherwise (with the typed rejection
// reason when a submitted binding failed validation). This is the ONE
// definition of Supported, consumed by readiness issuance and by the
// executor's certificate revalidation alike. Answers are per-callable
// and non-transitive.
class ReferenceEngineCapabilityAuthority final
    : public SourceExecutionCapabilityAuthority {
public:
  explicit ReferenceEngineCapabilityAuthority(
      const ReferenceProgramPreparation &preparation)
      : preparation_(preparation) {}

  [[nodiscard]] SourceExecutionAvailabilityAnswer
  queryExecutionAvailability(ResolvedCallableIdentity callable) const override;

private:
  const ReferenceProgramPreparation &preparation_;
};

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_REFERENCEPROGRAMPREPARATION_H
