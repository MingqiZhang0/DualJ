#include "DualJ/Source/SourceControlFlowAnalysis.h"

#include "DualJ/Source/SourceArtifactPromotionOracle.h"

#include "DualJ/Tool/PerfDetail.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <utility>

#include "DualJ/Semantics/DataflowTransfer.h"
#include "DualJ/Semantics/NumericClassificationAuthority.h"
#include "DualJ/Source/ExactSqrtIntrinsic.h"
#include "DualJ/Source/ApproximationIntrinsics.h"
#include "DualJ/Source/OutputIntrinsics.h"
#include "DualJ/Source/SourceFieldRead.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/TypeObservation.h"

namespace dualj::source {
using namespace semantics;

std::optional<SourceCleanupGuardKind>
classifySourceOwnedCurrentCleanupGuard(const SourceBindingFlowFact &binding) {
  return classifySourceOwnedCurrentCleanupGuard(
      binding, intrinsicTypeSemantics(binding.core.type));
}

std::optional<SourceCleanupGuardKind>
classifySourceOwnedCurrentCleanupGuard(
    const SourceBindingFlowFact &binding,
    std::optional<TypeSemantics> semantics) {
  // Unknown type semantics are not a permission: an unresolvable type
  // yields no guard classification rather than a guessed cleanup-free one.
  if (!semantics.has_value() || !semantics->requiresCleanup ||
      binding.core.init == InitState::Uninitialized ||
      binding.ownership == SourceOwnershipFlowState::Borrowed ||
      binding.ownership == SourceOwnershipFlowState::NotApplicable)
    return std::nullopt;

  const bool valuePresenceIsConditional =
      binding.core.init == InitState::MaybeInitialized;
  const bool responsibilityIsConditional =
      binding.ownership == SourceOwnershipFlowState::MaybeOwned;
  if (valuePresenceIsConditional && responsibilityIsConditional)
    return SourceCleanupGuardKind::
        CurrentValueAndOwnedCleanupResponsibilityPresent;
  if (valuePresenceIsConditional)
    return SourceCleanupGuardKind::CurrentValuePresent;
  if (responsibilityIsConditional)
    return SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent;
  return SourceCleanupGuardKind::Always;
}

#ifndef DUALJ_FLOW_FACTS_PER_PAGE
#define DUALJ_FLOW_FACTS_PER_PAGE 8
#endif

static_assert(DUALJ_FLOW_FACTS_PER_PAGE == 4 ||
              DUALJ_FLOW_FACTS_PER_PAGE == 8 ||
              DUALJ_FLOW_FACTS_PER_PAGE == 16);

enum class Qv006ResearchCallSite : std::uint8_t {
  Direct,
  JoinLeft,
  JoinRight,
};

struct Qv006ResearchLookup {
  bool hit = false;
  bool value = false;
};

enum class SourceFlowValidationMode : std::uint8_t {
  Reference,
  Validated,
  Verify,
};

enum class SourceScopeProjectionMode : std::uint8_t {
  Reference,
  Fast,
  Verify,
};

[[nodiscard]] SourceScopeProjectionMode sourceScopeProjectionMode() {
  static const auto mode = [] {
    const char *raw = std::getenv("DUALJ_PROJECT_MODE");
    // F7-7R2 qualified production default. Explicit reference permanently
    // preserves the independently executable authoritative oracle, and
    // unrecognized values continue to fail safe to it.
    if (raw == nullptr)
      return SourceScopeProjectionMode::Fast;
    const std::string_view value{raw};
    if (value == "fast" || value == "FAST")
      return SourceScopeProjectionMode::Fast;
    if (value == "verify" || value == "VERIFY")
      return SourceScopeProjectionMode::Verify;
    return SourceScopeProjectionMode::Reference;
  }();
  return mode;
}

[[nodiscard]] SourceFlowValidationMode sourceFlowValidationMode() {
  static const auto mode = [] {
    const char *raw = std::getenv("DUALJ_FLOW_VALIDATION");
    // F7-6R3 frozen interface: unset is the certificate-backed production
    // path; explicit validated remains backward compatible; unrecognized
    // values fail safe to the independently executable canonical oracle.
    if (raw == nullptr)
      return SourceFlowValidationMode::Validated;
    const std::string_view value{raw};
    if (value == "validated" || value == "VALIDATED")
      return SourceFlowValidationMode::Validated;
    if (value == "verify" || value == "VERIFY")
      return SourceFlowValidationMode::Verify;
    return SourceFlowValidationMode::Reference;
  }();
  return mode;
}

[[nodiscard]] bool forceUnknownFlowValidation() {
  static const bool force = [] {
    const char *raw = std::getenv("DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN");
    return raw != nullptr && raw[0] != '\0' && raw[0] != '0';
  }();
  return force;
}

template <typename TypeSemanticsResolver>
[[nodiscard]] bool isSourceBindingFlowFactWellFormedCanonical(
    const SourceBindingFlowFact &binding,
    TypeSemanticsResolver &&resolveSemantics) {
  if (!isDataflowBindingFactWellFormed(binding.core))
    return false;
  if (binding.core.init == InitState::Initialized &&
      binding.absentCauses.bits != 0)
    return false;
  if (binding.core.init != InitState::Initialized &&
      binding.absentCauses.bits == 0)
    return false;
  const auto bindingSemantics = resolveSemantics(binding.core.type);
  if (!bindingSemantics.has_value())
    return false;
  if (bindingSemantics->requiresCleanup) {
    if (binding.ownership == SourceOwnershipFlowState::NotApplicable)
      return false;
  } else if (binding.ownership != SourceOwnershipFlowState::NotApplicable) {
    return false;
  }
  return binding.capabilityValidity !=
             CallCapabilityValidity::ExpiredConsumedRoot ||
         binding.lifetimeRoot.kind() == IdentityState::Kind::Exact;
}

class SourceFlowSchema {
public:
  explicit SourceFlowSchema(std::vector<BindingId> bindings)
      : bindings_(std::move(bindings)) {
    std::sort(bindings_.begin(), bindings_.end());
    bindings_.erase(std::unique(bindings_.begin(), bindings_.end()),
                    bindings_.end());
    if (bindings_.size() > std::numeric_limits<std::uint32_t>::max())
      throw std::length_error("flow schema exceeds FlowSlot capacity");
    if (bindings_.empty())
      return;
    base_ = bindings_.front().value();
    const auto maximum = bindings_.back().value();
    const auto distance = maximum - base_;
    if (distance >= std::numeric_limits<std::size_t>::max())
      throw std::length_error("flow schema BindingId interval is too large");
    const auto interval = static_cast<std::size_t>(distance) + 1;
    slotByOrdinal_.assign(static_cast<std::size_t>(interval), noSlot);
    for (std::size_t index = 0; index < bindings_.size(); ++index) {
      const auto ordinal = bindings_[index].value() - base_;
      slotByOrdinal_[static_cast<std::size_t>(ordinal)] =
          static_cast<std::uint32_t>(index);
    }
  }

  [[nodiscard]] std::optional<FlowSlot> slot(BindingId binding) const {
    if (slotByOrdinal_.empty() || binding.value() < base_)
      return std::nullopt;
    const auto ordinal = binding.value() - base_;
    if (ordinal >= slotByOrdinal_.size())
      return std::nullopt;
    const auto value = slotByOrdinal_[static_cast<std::size_t>(ordinal)];
    return value == noSlot ? std::nullopt
                           : std::optional<FlowSlot>{FlowSlot{value}};
  }

  [[nodiscard]] BindingId binding(FlowSlot slot) const {
    return bindings_[slot.value()];
  }
  [[nodiscard]] std::size_t size() const { return bindings_.size(); }
  [[nodiscard]] std::size_t estimatedRetainedBytes() const {
    return slotByOrdinal_.capacity() * sizeof(std::uint32_t) +
           bindings_.capacity() * sizeof(BindingId);
  }

private:
  static constexpr std::uint32_t noSlot =
      std::numeric_limits<std::uint32_t>::max();
  std::uint64_t base_ = 0;
  std::vector<std::uint32_t> slotByOrdinal_;
  std::vector<BindingId> bindings_;
};

class FlowStateArena {
public:
  explicit FlowStateArena(
      std::vector<BindingId> bindings,
      std::shared_ptr<const SourceFlowValidationAuthority> authority = {},
      std::uint64_t functionId = 0)
      : schema_(std::move(bindings)), primaryStatic_(schema_.size()),
        validationAuthority_(std::move(authority)), functionId_(functionId) {
    if (tool::PerfDetail::qv006ResearchEnabled())
      ++tool::PerfDetail::qv006ArenaCount;
    StateRoot root;
    for (std::size_t begin = 0; begin < schema_.size();
         begin += factsPerPage)
      root.pages.push_back(addPage(FactPage{}));
    const auto rootId = addRoot(std::move(root));
    Domain domain;
    domain.active.assign((schema_.size() + 63) / 64, 0);
    empty_ = addState(
        addDomain(std::move(domain)), rootId,
        validationAuthority_ ? FlowStateValidation::Valid
                             : FlowStateValidation::Unknown,
        validationAuthority_ ? FlowStateValidationOrigin::Empty
                             : functionId_ == 0
                                   ? FlowStateValidationOrigin::StandaloneUnknown
                                   : FlowStateValidationOrigin::UnprovenUnknown);
  }

  [[nodiscard]] SourceFlowEnvironment emptyEnvironment() {
    return SourceFlowEnvironment{this, empty_};
  }

  [[nodiscard]] SourceFlowEnvironment
  environment(std::vector<SourceBindingFlowFact> bindings) {
    auto result = emptyEnvironment();
    std::sort(bindings.begin(), bindings.end(),
              [](const SourceBindingFlowFact &lhs,
                 const SourceBindingFlowFact &rhs) {
                return lhs.core.binding < rhs.core.binding;
              });
    for (auto &fact : bindings)
      set(result, std::move(fact));
    return result;
  }

  [[nodiscard]] std::vector<SourceBindingFlowFact>
  materialize(FlowStateId state) const {
    const auto &record = checked(states_, state.value(), "FlowStateId");
    const auto &domain = checked(domains_, record.domain.value(), "DomainId");
    std::vector<SourceBindingFlowFact> result;
    result.reserve(domain.count);
    for (std::size_t index = 0; index < schema_.size(); ++index) {
      const FlowSlot slot{static_cast<std::uint32_t>(index)};
      if (isActive(domain, slot))
        result.push_back(materializeFact(record, slot));
    }
    return result;
  }

  [[nodiscard]] std::optional<SourceBindingFlowFact>
  find(FlowStateId state, BindingId binding) const {
    const auto slot = schema_.slot(binding);
    if (!slot.has_value())
      return std::nullopt;
    const auto &record = checked(states_, state.value(), "FlowStateId");
    const auto &domain = checked(domains_, record.domain.value(), "DomainId");
    if (!isActive(domain, *slot))
      return std::nullopt;
    return materializeFact(record, *slot);
  }

  [[nodiscard]] std::size_t size(FlowStateId state) const {
    const auto &record = checked(states_, state.value(), "FlowStateId");
    return checked(domains_, record.domain.value(), "DomainId").count;
  }

  [[nodiscard]] DomainId domain(FlowStateId state) const {
    return checked(states_, state.value(), "FlowStateId").domain;
  }

  void set(SourceFlowEnvironment &environment, SourceBindingFlowFact fact,
           std::optional<FlowStateValidationOrigin> requestedOrigin =
               std::nullopt,
           bool publicationMustBeUnknown = false) {
    const auto slot = schema_.slot(fact.core.binding);
    if (!slot.has_value())
      throw std::invalid_argument("binding is outside immutable flow schema");
    const auto candidate = compactFact(*slot, fact);
    const auto &oldState = checked(states_, environment.state_.value(),
                                   "FlowStateId");
    const auto &oldDomain =
        checked(domains_, oldState.domain.value(), "DomainId");
    const bool active = isActive(oldDomain, *slot);
    if (active && dynamicFact(oldState, *slot) == candidate) {
      return;
    }

    FlowStateValidation validation = FlowStateValidation::Unknown;
    if (!publicationMustBeUnknown &&
        stateValidation(environment.state_) == FlowStateValidation::Valid &&
        validationAuthority_) {
      const bool detail = tool::PerfDetail::enabled();
      const auto start = detail ? std::optional{std::chrono::steady_clock::now()}
                                : std::nullopt;
      if (detail)
        ++tool::PerfDetail::qv006FactLocalValidationCount;
      const bool valid = isSourceBindingFlowFactWellFormedCanonical(
          materializeFact(*slot, candidate), [this](SemanticType type) {
            return validationAuthority_->typeSemantics(type);
          });
      if (start.has_value())
        tool::PerfDetail::qv006FactLocalValidationNs +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - *start)
                .count();
      validation = valid ? FlowStateValidation::Valid
                         : FlowStateValidation::Invalid;
    }

    auto domainId = oldState.domain;
    if (!active) {
      auto domainCopy = oldDomain;
      setActive(domainCopy, *slot);
      ++domainCopy.count;
      domainId = addDomain(std::move(domainCopy));
    }

    auto root = checked(roots_, oldState.root.value(), "StateRootId");
    const auto pageIndex = slot->value() / factsPerPage;
    const auto pageOffset = slot->value() % factsPerPage;
    auto page = checked(pages_, root.pages[pageIndex].value(), "PageId");
    page.facts[pageOffset] = candidate;
    root.pages[pageIndex] = addPage(std::move(page));
    environment.state_ = addState(
        domainId, addRoot(std::move(root)), validation,
        requestedOrigin.value_or(active ? FlowStateValidationOrigin::Update
                                        : FlowStateValidationOrigin::Insert));
  }

  void project(SourceFlowEnvironment &environment,
               std::span<const BindingId> retained) {
    const auto &oldState = checked(states_, environment.state_.value(),
                                   "FlowStateId");
    const auto &oldDomain =
        checked(domains_, oldState.domain.value(), "DomainId");
    Domain projected;
    projected.active.assign(oldDomain.active.size(), 0);
    for (const auto binding : retained) {
      const auto slot = schema_.slot(binding);
      if (slot.has_value() && isActive(oldDomain, *slot) &&
          !isActive(projected, *slot)) {
        setActive(projected, *slot);
        ++projected.count;
      }
    }
    if (projected.active == oldDomain.active)
      return;
    const auto inherited = stateValidation(environment.state_);
    environment.state_ = addState(
        addDomain(std::move(projected)), oldState.root,
        inherited == FlowStateValidation::Valid ? FlowStateValidation::Valid
                                                : FlowStateValidation::Unknown,
        FlowStateValidationOrigin::Project);
  }

  [[nodiscard]] FlowStateValidation stateValidation(FlowStateId state) const {
    return checked(validations_, state.value(), "FlowState validation");
  }

  [[nodiscard]] FlowStateValidationOrigin
  stateValidationOrigin(FlowStateId state) const {
    return checked(validationOrigins_, state.value(),
                   "FlowState validation origin");
  }

  [[nodiscard]] bool authorityMatches(
      const std::shared_ptr<const SourceFlowValidationAuthority> &authority)
      const {
    return validationAuthority_ && validationAuthority_ == authority;
  }

  [[nodiscard]] std::optional<SourceFlowEnvironment>
  join(const SourceFlowEnvironment &lhs,
       const SourceFlowEnvironment &rhs);

  [[nodiscard]] Qv006ResearchLookup
  researchLookup(FlowStateId state, std::uint64_t authority,
                 std::size_t bindingCount, Qv006ResearchCallSite callSite,
                 bool authoritative, std::uint64_t authoritativeNs) {
    using Clock = std::chrono::steady_clock;
    const auto lookupStart = Clock::now();
    const auto table = qv006Shadow_.find(authority);
    Qv006ResearchEntry *entry = nullptr;
    if (table != qv006Shadow_.end() && state.value() < table->second.size() &&
        table->second[state.value()].cached != 0)
      entry = &table->second[state.value()];
    const auto lookupElapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            Clock::now() - lookupStart)
            .count();
    ++tool::PerfDetail::qv006ShadowLookups;
    tool::PerfDetail::qv006ShadowLookupNs += lookupElapsed;
    tool::PerfDetail::qv006TotalB += bindingCount;
    const auto b = static_cast<std::uint64_t>(bindingCount);
    tool::PerfDetail::qv006TotalBSquared += b * b;
    tool::PerfDetail::qv006MaxB =
        std::max(tool::PerfDetail::qv006MaxB, b);
    if (bindingCount <= 8)
      ++tool::PerfDetail::qv006BHistogram[0];
    else if (bindingCount <= 32)
      ++tool::PerfDetail::qv006BHistogram[1];
    else if (bindingCount <= 128)
      ++tool::PerfDetail::qv006BHistogram[2];
    else if (bindingCount <= 512)
      ++tool::PerfDetail::qv006BHistogram[3];
    else
      ++tool::PerfDetail::qv006BHistogram[4];
    if (authoritative)
      ++tool::PerfDetail::qv006TrueCount;
    else
      ++tool::PerfDetail::qv006FalseCount;

    if (qv006StateSeen_.size() <= state.value())
      qv006StateSeen_.resize(static_cast<std::size_t>(state.value()) + 1, 0);
    if (qv006StateSeen_[state.value()] == 0) {
      qv006StateSeen_[state.value()] = 1;
      ++tool::PerfDetail::qv006UniqueStateIdsChecked;
    }

    if (entry == nullptr) {
      ++tool::PerfDetail::qv006UniqueCacheKeys;
      tool::PerfDetail::qv006UniqueB += bindingCount;
      tool::PerfDetail::qv006UniqueBSquared += b * b;
      tool::PerfDetail::qv006UniqueAuthoritativeNs += authoritativeNs;
      return {};
    }

    ++tool::PerfDetail::qv006RepeatedStateChecks;
    ++tool::PerfDetail::qv006CacheableRepeats;
    tool::PerfDetail::qv006RepeatedAuthoritativeNs += authoritativeNs;
    const auto oldBucket = checksBucket(entry->checks);
    --tool::PerfDetail::qv006ChecksPerStateHistogram[oldBucket];
    ++entry->checks;
    ++tool::PerfDetail::qv006ChecksPerStateHistogram[
        checksBucket(entry->checks)];
    observeRole(*entry, callSite);
    return Qv006ResearchLookup{true, entry->cached == 2};
  }

  void researchInsert(FlowStateId state, std::uint64_t authority,
                      Qv006ResearchCallSite callSite, bool value) {
    using Clock = std::chrono::steady_clock;
    const auto insertionStart = Clock::now();
    auto [table, insertedTable] = qv006Shadow_.try_emplace(authority);
    if (insertedTable)
      tool::PerfDetail::qv006ShadowActualBytes +=
          sizeof(decltype(qv006Shadow_)::value_type);
    const auto oldCapacity = table->second.capacity();
    if (table->second.size() <= state.value())
      table->second.resize(static_cast<std::size_t>(state.value()) + 1);
    const auto newCapacity = table->second.capacity();
    tool::PerfDetail::qv006ShadowDenseByteCapacity +=
        newCapacity - oldCapacity;
    tool::PerfDetail::qv006ShadowActualBytes +=
        (newCapacity - oldCapacity) * sizeof(Qv006ResearchEntry);
    auto &entry = table->second[state.value()];
    entry.cached = value ? 2 : 1;
    entry.checks = 1;
    observeRole(entry, callSite);
    ++tool::PerfDetail::qv006ChecksPerStateHistogram[0];
    ++tool::PerfDetail::qv006ShadowInsertions;
    ++tool::PerfDetail::qv006ShadowLogicalBytes;
    tool::PerfDetail::qv006ShadowInsertionNs +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            Clock::now() - insertionStart)
            .count();
  }

  void researchObservePair(const FlowStateArena &rhsArena,
                           FlowStateId lhs, FlowStateId rhs,
                           std::uint64_t authority) {
    ++tool::PerfDetail::qv006PairChecks;
    const Qv006PairKey key{&rhsArena, authority, lhs.value(), rhs.value()};
    auto [position, inserted] = qv006PairChecks_.try_emplace(key, 1);
    if (inserted) {
      ++tool::PerfDetail::qv006UniquePairs;
    } else {
      ++position->second;
      ++tool::PerfDetail::qv006RepeatedPairs;
    }
  }

  [[nodiscard]] std::size_t estimatedRetainedBytes() const {
    std::size_t bytes = sizeof(*this);
    bytes += schema_.estimatedRetainedBytes();
    bytes += primaryStatic_.capacity() *
             sizeof(decltype(primaryStatic_)::value_type);
    bytes += staticOverrides_.capacity() * sizeof(BindingStaticInfo);
    bytes += witnesses_.capacity() * sizeof(SourceSpan);
    bytes += witnessLookup_.size() *
             sizeof(decltype(witnessLookup_)::value_type);
    bytes += pages_.capacity() * sizeof(FactPage);
    bytes += roots_.capacity() * sizeof(StateRoot);
    for (const auto &root : roots_)
      bytes += root.pages.capacity() * sizeof(PageId);
    bytes += domains_.capacity() * sizeof(Domain);
    for (const auto &domain : domains_)
      bytes += domain.active.capacity() * sizeof(std::uint64_t);
    bytes += states_.capacity() * sizeof(State);
    bytes += validations_.capacity() * sizeof(FlowStateValidation);
    bytes += validationOrigins_.capacity() *
             sizeof(FlowStateValidationOrigin);
    return bytes;
  }

private:
  friend class SourceFlowEnvironment;
  friend struct FlowValidationAccess;
  static constexpr std::size_t factsPerPage = DUALJ_FLOW_FACTS_PER_PAGE;
  static constexpr std::uint32_t noSideId =
      std::numeric_limits<std::uint32_t>::max();

  struct BindingStaticInfo {
    BindingId binding;
    SemanticType type;
    SourceSpan declarationSpan;
    // Gate D: the declared exact-classification domain is slot-STATIC
    // binding metadata (exactly like the key type): it never varies
    // between flow states of one binding, so it rides on the compacted
    // static info, never on the dynamic fact.
    bool exactClassDomain = false;
    friend bool operator==(const BindingStaticInfo &,
                           const BindingStaticInfo &) = default;
  };

  // 224-byte SourceBindingFlowFact payload reduced to the state-varying data.
  // Exact identity payloads remain uint64_t; non-Exact kinds ignore the zeroed
  // payload. Canonical side IDs preserve full static/witness equality.
  struct DynamicFlowFact {
    std::uint64_t identityValue = 0;
    std::uint64_t lifetimeRootValue = 0;
    std::uint32_t staticOverride = noSideId;
    std::uint32_t neverWitness = noSideId;
    std::uint32_t movedWitness = noSideId;
    InitState init = InitState::Uninitialized;
    ExactClassPossibilities exactClassPossibilities =
        ExactClassPossibilities::None;
    IdentityState::Kind identityKind = IdentityState::Kind::None;
    SourceOwnershipFlowState ownership =
        SourceOwnershipFlowState::NotApplicable;
    IdentityState::Kind lifetimeRootKind = IdentityState::Kind::Unknown;
    CallCapabilityValidity capabilityValidity = CallCapabilityValidity::Valid;
    std::uint8_t absentBits = 0;
    friend bool operator==(const DynamicFlowFact &,
                           const DynamicFlowFact &) = default;
  };
  static_assert(sizeof(DynamicFlowFact) <= 40);

  struct FactPage {
    std::array<DynamicFlowFact, factsPerPage> facts{};
  };
  struct StateRoot {
    std::vector<PageId> pages;
  };
  struct Domain {
    std::vector<std::uint64_t> active;
    std::size_t count = 0;
  };
  struct State {
    DomainId domain;
    StateRootId root;
  };

  struct Qv006ResearchEntry {
    // 0 = unknown, 1 = cached false, 2 = cached true.
    std::uint8_t cached = 0;
    std::uint32_t checks = 0;
    std::uint32_t leftChecks = 0;
    std::uint32_t rightChecks = 0;
    std::uint32_t directChecks = 0;
  };

  struct Qv006PairKey {
    const FlowStateArena *rhsArena;
    std::uint64_t authority;
    std::uint32_t lhs;
    std::uint32_t rhs;
    friend bool operator<(const Qv006PairKey &a, const Qv006PairKey &b) {
      if (a.rhsArena != b.rhsArena)
        return std::less<const FlowStateArena *>{}(a.rhsArena, b.rhsArena);
      return std::tie(a.authority, a.lhs, a.rhs) <
             std::tie(b.authority, b.lhs, b.rhs);
    }
  };

  [[nodiscard]] static std::size_t checksBucket(std::uint32_t checks) {
    if (checks <= 1)
      return 0;
    if (checks == 2)
      return 1;
    if (checks <= 4)
      return 2;
    if (checks <= 8)
      return 3;
    if (checks <= 16)
      return 4;
    return 5;
  }

  static void observeRole(Qv006ResearchEntry &entry,
                          Qv006ResearchCallSite callSite) {
    switch (callSite) {
    case Qv006ResearchCallSite::JoinLeft:
      ++tool::PerfDetail::qv006LeftChecks;
      if (entry.leftChecks++ != 0)
        ++tool::PerfDetail::qv006RepeatedLeftStates;
      return;
    case Qv006ResearchCallSite::JoinRight:
      ++tool::PerfDetail::qv006RightChecks;
      if (entry.rightChecks++ != 0)
        ++tool::PerfDetail::qv006RepeatedRightStates;
      return;
    case Qv006ResearchCallSite::Direct:
      ++tool::PerfDetail::qv006DirectChecks;
      if (entry.directChecks++ != 0)
        ++tool::PerfDetail::qv006RepeatedDirectStates;
      return;
    }
  }

  struct SourceSpanLess {
    [[nodiscard]] bool operator()(SourceSpan lhs, SourceSpan rhs) const {
      if (lhs.begin.offset != rhs.begin.offset)
        return lhs.begin.offset < rhs.begin.offset;
      if (lhs.begin.line != rhs.begin.line)
        return lhs.begin.line < rhs.begin.line;
      if (lhs.begin.column != rhs.begin.column)
        return lhs.begin.column < rhs.begin.column;
      if (lhs.end.offset != rhs.end.offset)
        return lhs.end.offset < rhs.end.offset;
      if (lhs.end.line != rhs.end.line)
        return lhs.end.line < rhs.end.line;
      return lhs.end.column < rhs.end.column;
    }
  };

  template <typename T>
  [[nodiscard]] static const T &checked(const std::vector<T> &items,
                                        std::uint32_t index,
                                        const char *kind) {
    if (index >= items.size())
      throw std::out_of_range(kind);
    return items[index];
  }

  template <typename Id, typename Container>
  [[nodiscard]] static Id checkedId(const Container &items, const char *kind) {
    if (items.size() >= std::numeric_limits<std::uint32_t>::max())
      throw std::length_error(kind);
    return Id{static_cast<std::uint32_t>(items.size())};
  }

  [[nodiscard]] static IdentityState expandIdentity(IdentityState::Kind kind,
                                                     std::uint64_t value) {
    switch (kind) {
    case IdentityState::Kind::None:
      return IdentityState::none();
    case IdentityState::Kind::Exact:
      return IdentityState::exact(ValueInstanceId{value});
    case IdentityState::Kind::Choice:
      return IdentityState::choice();
    case IdentityState::Kind::Unknown:
      return IdentityState::unknown();
    }
    throw std::invalid_argument("invalid compact IdentityState kind");
  }

  [[nodiscard]] static std::uint64_t identityValue(IdentityState identity) {
    const auto exact = identity.exactValue();
    return exact.has_value() ? exact->value() : 0;
  }

  [[nodiscard]] std::uint32_t
  internWitness(const std::optional<SourceSpan> &witness) {
    if (!witness.has_value())
      return noSideId;
    const auto found = witnessLookup_.find(*witness);
    if (found != witnessLookup_.end())
      return found->second;
    if (witnesses_.size() >= noSideId)
      throw std::length_error("flow witness capacity exhausted");
    const auto id = static_cast<std::uint32_t>(witnesses_.size());
    witnesses_.push_back(*witness);
    witnessLookup_.emplace(*witness, id);
    return id;
  }

  [[nodiscard]] std::optional<SourceSpan>
  expandWitness(std::uint32_t id) const {
    if (id == noSideId)
      return std::nullopt;
    return checked(witnesses_, id, "flow witness ID");
  }

  [[nodiscard]] std::uint32_t
  internStaticOverride(const BindingStaticInfo &info) {
    for (std::size_t index = 0; index < staticOverrides_.size(); ++index)
      if (staticOverrides_[index] == info)
        return static_cast<std::uint32_t>(index);
    if (staticOverrides_.size() >= noSideId)
      throw std::length_error("flow static override capacity exhausted");
    staticOverrides_.push_back(info);
    return static_cast<std::uint32_t>(staticOverrides_.size() - 1);
  }

  [[nodiscard]] DynamicFlowFact compactFact(FlowSlot slot,
                                             const SourceBindingFlowFact &fact) {
    const BindingStaticInfo info{fact.core.binding, fact.core.type,
                                 fact.declarationSpan,
                                 fact.core.declaredDomain.has_value()};
    auto &primary = primaryStatic_[slot.value()];
    if (!primary.has_value())
      primary = info;
    const auto staticOverride =
        *primary == info ? noSideId : internStaticOverride(info);
    return DynamicFlowFact{
        identityValue(fact.core.identity), identityValue(fact.lifetimeRoot),
        staticOverride,
        internWitness(fact.absentCauses.neverInitializedWitness),
        internWitness(fact.absentCauses.movedFromWitness), fact.core.init,
        fact.core.exactClassPossibilities,
        fact.core.identity.kind(), fact.ownership, fact.lifetimeRoot.kind(),
        fact.capabilityValidity, fact.absentCauses.bits};
  }

  [[nodiscard]] const BindingStaticInfo &
  staticInfo(FlowSlot slot, const DynamicFlowFact &dynamic) const {
    if (dynamic.staticOverride != noSideId)
      return checked(staticOverrides_, dynamic.staticOverride,
                     "flow static override ID");
    const auto &primary = primaryStatic_[slot.value()];
    if (!primary.has_value())
      throw std::logic_error("active flow slot has no static information");
    return *primary;
  }

  [[nodiscard]] SourceBindingFlowFact materializeFact(const State &state,
                                                       FlowSlot slot) const {
    const auto &dynamic = dynamicFact(state, slot);
    return materializeFact(slot, dynamic);
  }

  [[nodiscard]] SourceBindingFlowFact
  materializeFact(FlowSlot slot, const DynamicFlowFact &dynamic) const {
    const auto &info = staticInfo(slot, dynamic);
    return SourceBindingFlowFact{
        DataflowBindingFact{
            info.binding, info.type, dynamic.init,
            expandIdentity(dynamic.identityKind, dynamic.identityValue),
            info.exactClassDomain
                ? std::optional<semantics::DeclaredExactClassDomain>{
                      semantics::DeclaredExactClassDomain{}}
                : std::nullopt,
            dynamic.exactClassPossibilities},
        SourceAbsentCauseSummary{dynamic.absentBits,
                                 expandWitness(dynamic.neverWitness),
                                 expandWitness(dynamic.movedWitness)},
        info.declarationSpan, dynamic.ownership,
        expandIdentity(dynamic.lifetimeRootKind, dynamic.lifetimeRootValue),
        dynamic.capabilityValidity};
  }

  [[nodiscard]] PageId addPage(FactPage page) {
    const auto id = checkedId<PageId>(pages_, "PageId capacity exhausted");
    pages_.push_back(std::move(page));
    return id;
  }

  [[nodiscard]] StateRootId addRoot(StateRoot root) {
    const auto id =
        checkedId<StateRootId>(roots_, "StateRootId capacity exhausted");
    roots_.push_back(std::move(root));
    return id;
  }

  [[nodiscard]] DomainId addDomain(Domain domain) {
    const auto id = checkedId<DomainId>(domains_, "DomainId capacity exhausted");
    domains_.push_back(std::move(domain));
    return id;
  }

  [[nodiscard]] FlowStateId addState(DomainId domain, StateRootId root,
                                     FlowStateValidation validation,
                                     FlowStateValidationOrigin origin) {
    const auto id =
        checkedId<FlowStateId>(states_, "FlowStateId capacity exhausted");
    states_.push_back(State{domain, root});
    if (forceUnknownFlowValidation() &&
        validation != FlowStateValidation::Unknown)
      validation = FlowStateValidation::Unknown;
    const auto oldValidationCapacity = validations_.capacity();
    const auto oldOriginCapacity = validationOrigins_.capacity();
    validations_.push_back(validation);
    validationOrigins_.push_back(origin);
    if (tool::PerfDetail::enabled()) {
      tool::PerfDetail::qv006CertificateLogicalBytes +=
          sizeof(FlowStateValidation) + sizeof(FlowStateValidationOrigin);
      tool::PerfDetail::qv006CertificateCapacityBytes +=
          (validations_.capacity() - oldValidationCapacity) *
              sizeof(FlowStateValidation) +
          (validationOrigins_.capacity() - oldOriginCapacity) *
              sizeof(FlowStateValidationOrigin);
      tool::PerfDetail::qv006EmbeddedStateBytes =
          std::max(tool::PerfDetail::qv006EmbeddedStateBytes,
                   static_cast<std::uint64_t>(sizeof(State)));
      switch (validation) {
      case FlowStateValidation::Valid:
        ++tool::PerfDetail::qv006StatesPublishedValid;
        break;
      case FlowStateValidation::Invalid:
        ++tool::PerfDetail::qv006StatesPublishedInvalid;
        break;
      case FlowStateValidation::Unknown:
        ++tool::PerfDetail::qv006StatesPublishedUnknown;
        break;
      }
      ++tool::PerfDetail::qv006ProvenanceCounts[
          static_cast<std::size_t>(origin)];
    }
    if (tool::PerfDetail::qv006ResearchEnabled()) {
      ++tool::PerfDetail::qv006StatesCreated;
      tool::PerfDetail::qv006MaxStatesPerArena = std::max(
          tool::PerfDetail::qv006MaxStatesPerArena,
          static_cast<std::uint64_t>(states_.size()));
      tool::PerfDetail::qv006MaxRawStateId = std::max(
          tool::PerfDetail::qv006MaxRawStateId,
          static_cast<std::uint64_t>(id.value()));
    }
    return id;
  }

  [[nodiscard]] static bool isActive(const Domain &domain, FlowSlot slot) {
    const auto word = slot.value() / 64;
    const auto bit = slot.value() % 64;
    return (domain.active[word] & (std::uint64_t{1} << bit)) != 0;
  }

  static void setActive(Domain &domain, FlowSlot slot) {
    const auto word = slot.value() / 64;
    const auto bit = slot.value() % 64;
    domain.active[word] |= std::uint64_t{1} << bit;
  }

  [[nodiscard]] const DynamicFlowFact &dynamicFact(const State &state,
                                                    FlowSlot slot) const {
    const auto &root = checked(roots_, state.root.value(), "StateRootId");
    const auto pageIndex = slot.value() / factsPerPage;
    const auto pageOffset = slot.value() % factsPerPage;
    const auto &page = checked(pages_, root.pages[pageIndex].value(), "PageId");
    return page.facts[pageOffset];
  }

  SourceFlowSchema schema_;
  std::vector<std::optional<BindingStaticInfo>> primaryStatic_;
  std::vector<BindingStaticInfo> staticOverrides_;
  std::vector<SourceSpan> witnesses_;
  std::map<SourceSpan, std::uint32_t, SourceSpanLess> witnessLookup_;
  std::vector<FactPage> pages_;
  std::vector<StateRoot> roots_;
  std::vector<Domain> domains_;
  std::vector<State> states_;
  std::vector<FlowStateValidation> validations_;
  std::vector<FlowStateValidationOrigin> validationOrigins_;
  std::shared_ptr<const SourceFlowValidationAuthority> validationAuthority_;
  std::uint64_t functionId_ = 0;
  std::map<std::uint64_t, std::vector<Qv006ResearchEntry>> qv006Shadow_;
  std::vector<std::uint8_t> qv006StateSeen_;
  std::map<Qv006PairKey, std::uint64_t> qv006PairChecks_;
  FlowStateId empty_{0};
};

struct Qv006ResearchAccess {
  [[nodiscard]] static std::uint64_t authority(
      const SourceProgramTypeContext *typeContext) {
    // TypeUniverseId never issues zero, so zero is an unambiguous coordinate
    // for the explicitly intrinsic-only validation authority.
    return typeContext == nullptr ? 0 : typeContext->identity().value();
  }

  [[nodiscard]] static Qv006ResearchLookup
  lookup(const SourceFlowEnvironment &environment, std::uint64_t authority,
         std::size_t bindingCount, Qv006ResearchCallSite callSite,
         bool authoritative, std::uint64_t authoritativeNs) {
    return environment.arena_->researchLookup(
        environment.state_, authority, bindingCount, callSite, authoritative,
        authoritativeNs);
  }

  static void insert(const SourceFlowEnvironment &environment,
                     std::uint64_t authority,
                     Qv006ResearchCallSite callSite, bool value) {
    environment.arena_->researchInsert(environment.state_, authority,
                                       callSite, value);
  }

  static void observePair(const SourceFlowEnvironment &lhs,
                          const SourceFlowEnvironment &rhs,
                          std::uint64_t authority) {
    lhs.arena_->researchObservePair(*rhs.arena_, lhs.state_, rhs.state_,
                                    authority);
  }

  [[nodiscard]] static const void *arenaIdentity(
      const SourceFlowEnvironment &environment) {
    return environment.arena_;
  }
};

struct FlowValidationAccess {
  [[nodiscard]] static FlowStateValidation
  validation(const SourceFlowEnvironment &environment) {
    return environment.arena_->stateValidation(environment.state_);
  }

  [[nodiscard]] static FlowStateValidationOrigin
  origin(const SourceFlowEnvironment &environment) {
    return environment.arena_->stateValidationOrigin(environment.state_);
  }

  [[nodiscard]] static bool authorityMatches(
      const SourceFlowEnvironment &environment,
      const std::shared_ptr<const SourceFlowValidationAuthority> &authority) {
    return environment.arena_->authorityMatches(authority);
  }

  [[nodiscard]] static std::uint64_t
  functionId(const SourceFlowEnvironment &environment) {
    return environment.arena_->functionId_;
  }

  [[nodiscard]] static std::size_t
  schemaSize(const SourceFlowEnvironment &environment) {
    return environment.arena_->schema_.size();
  }

  [[nodiscard]] static bool
  hasAuthority(const SourceFlowEnvironment &environment) {
    return environment.arena_->validationAuthority_ != nullptr;
  }

  static void setCrossArena(SourceFlowEnvironment &environment,
                            SourceBindingFlowFact fact) {
    environment.arena_->set(
        environment, std::move(fact),
        FlowStateValidationOrigin::CrossArenaUnknown, true);
  }

  [[nodiscard]] static const void *
  arenaIdentity(const SourceFlowEnvironment &environment) {
    return environment.arena_;
  }

  [[nodiscard]] static constexpr std::size_t certificateBytesPerState() {
    return sizeof(FlowStateValidation) + sizeof(FlowStateValidationOrigin);
  }

  [[nodiscard]] static constexpr std::size_t embeddedStateBytes() {
    return sizeof(FlowStateArena::State);
  }
};

SourceFlowEnvironment::SourceFlowEnvironment()
    : arena_(nullptr), state_(FlowStateId{0}) {
  standaloneOwner_ =
      std::make_shared<FlowStateArena>(std::vector<BindingId>{});
  arena_ = standaloneOwner_.get();
  state_ = arena_->empty_;
}

SourceFlowEnvironment::SourceFlowEnvironment(
    std::vector<SourceBindingFlowFact> bindings)
    : arena_(nullptr), state_(FlowStateId{0}) {
  std::vector<BindingId> schema;
  schema.reserve(bindings.size());
  for (const auto &fact : bindings)
    schema.push_back(fact.core.binding);
  auto owner = std::make_shared<FlowStateArena>(std::move(schema));
  auto environment = owner->environment(std::move(bindings));
  arena_ = owner.get();
  state_ = environment.state_;
  standaloneOwner_ = std::move(owner);
}

SourceFlowEnvironment::SourceFlowEnvironment(
    FlowStateArena *arena, FlowStateId state,
    std::shared_ptr<FlowStateArena> owner)
    : arena_(arena), state_(state), standaloneOwner_(std::move(owner)) {}

SourceFlowValidationCertificateDebugInfo
inspectSourceFlowValidationCertificate(
    const SourceFlowEnvironment &environment) {
  return SourceFlowValidationCertificateDebugInfo{
      FlowValidationAccess::validation(environment),
      FlowValidationAccess::origin(environment),
      FlowValidationAccess::arenaIdentity(environment),
      environment.stateId().value(), environment.size(),
      FlowValidationAccess::certificateBytesPerState(),
      FlowValidationAccess::embeddedStateBytes(),
      FlowValidationAccess::hasAuthority(environment)};
}

std::vector<SourceBindingFlowFact> SourceFlowEnvironment::bindings() const {
  return arena_->materialize(state_);
}

std::size_t SourceFlowEnvironment::size() const { return arena_->size(state_); }

std::optional<SourceBindingFlowFact>
SourceFlowEnvironment::find(BindingId binding) const {
  return arena_->find(state_, binding);
}

bool SourceFlowEnvironment::contains(BindingId binding) const {
  return find(binding).has_value();
}

void SourceFlowEnvironment::set(SourceBindingFlowFact fact) {
  arena_->set(*this, std::move(fact));
}

void SourceFlowEnvironment::project(std::span<const BindingId> retained) {
  arena_->project(*this, retained);
}

DomainId SourceFlowEnvironment::domainId() const {
  return arena_->domain(state_);
}

bool SourceFlowEnvironment::sharesArenaWith(
    const SourceFlowEnvironment &other) const {
  return arena_ == other.arena_;
}

bool isSourceFlowProjectionIdentityNoop(
    const SourceFlowEnvironment &source,
    const SourceFlowEnvironment &domain) {
  return source.sharesArenaWith(domain) &&
         source.stateId() == domain.stateId();
}

std::optional<SourceFlowEnvironment> SourceFlowEnvironment::structurallyJoin(
    const SourceFlowEnvironment &other) const {
  if (arena_ != other.arena_)
    return std::nullopt;
  return arena_->join(*this, other);
}

namespace {
constexpr std::uint8_t flowPointBeforeReachable = 1;
constexpr std::uint8_t flowPointAfterReachable = 2;

[[nodiscard]] int compareFlowPointSpanOrder(const SourceSpan &lhs,
                                            const SourceSpan &rhs) {
  if (lhs.begin.offset != rhs.begin.offset)
    return lhs.begin.offset < rhs.begin.offset ? -1 : 1;
  if (lhs.begin.line != rhs.begin.line)
    return lhs.begin.line < rhs.begin.line ? -1 : 1;
  if (lhs.begin.column != rhs.begin.column)
    return lhs.begin.column < rhs.begin.column ? -1 : 1;
  if (lhs.end.offset != rhs.end.offset)
    return lhs.end.offset < rhs.end.offset ? -1 : 1;
  if (lhs.end.line != rhs.end.line)
    return lhs.end.line < rhs.end.line ? -1 : 1;
  if (lhs.end.column != rhs.end.column)
    return lhs.end.column < rhs.end.column ? -1 : 1;
  return 0;
}

[[nodiscard]] bool flowPointLookupKeyLess(const SourceFlowPoint &lhs,
                                          const SourceFlowPoint &rhs) {
  const auto spanOrder = compareFlowPointSpanOrder(lhs.span, rhs.span);
  if (spanOrder != 0)
    return spanOrder < 0;
  return static_cast<std::uint8_t>(lhs.syntaxKind) <
         static_cast<std::uint8_t>(rhs.syntaxKind);
}

[[nodiscard]] bool flowPointLookupKeyLess(SourceSpan lhsSpan,
                                          SourceSyntaxKind lhsKind,
                                          const SourceFlowPoint &rhs) {
  const auto spanOrder = compareFlowPointSpanOrder(lhsSpan, rhs.span);
  if (spanOrder != 0)
    return spanOrder < 0;
  return static_cast<std::uint8_t>(lhsKind) <
         static_cast<std::uint8_t>(rhs.syntaxKind);
}

} // namespace

bool SourceFlowPoint::beforeReachable() const {
  return (reachability_ & flowPointBeforeReachable) != 0;
}

bool SourceFlowPoint::afterReachable() const {
  return (reachability_ & flowPointAfterReachable) != 0;
}

void SourceControlFlowFunctionResult::appendFlowPoint(
    SourceSyntaxKind kind, SourceSpan pointSpan,
    const SourceNormalFlow &before, const SourceNormalFlow &after) {
  FlowStateArena *arena = flowStateArena.get();
  const auto adopt = [&](const SourceNormalFlow &flow) {
    if (!flow.reachable())
      return;
    const auto &environment = *flow.environment;
    if (arena == nullptr) {
      if (!environment.standaloneOwner_)
        throw std::invalid_argument(
            "flow point environment has no transferable arena owner");
      flowStateArena = environment.standaloneOwner_;
      arena = flowStateArena.get();
    }
    if (environment.arena_ != arena)
      throw std::invalid_argument(
          "flow point states belong to different result arenas");
  };
  adopt(before);
  adopt(after);

  std::uint8_t reachability = 0;
  if (before.reachable())
    reachability |= flowPointBeforeReachable;
  if (after.reachable())
    reachability |= flowPointAfterReachable;
  const auto beforeState =
      before.reachable() ? before.environment->stateId() : FlowStateId{0};
  const auto afterState =
      after.reachable() ? after.environment->stateId() : FlowStateId{0};
  flowPoints.push_back(
      SourceFlowPoint{pointSpan, kind, beforeState, afterState, reachability});
  flowPointLookupOrder_.clear();
}

void SourceControlFlowFunctionResult::finalizeFlowPointLookup() {
  flowPointLookupOrder_.resize(flowPoints.size());
  std::iota(flowPointLookupOrder_.begin(), flowPointLookupOrder_.end(), 0);
  std::sort(flowPointLookupOrder_.begin(), flowPointLookupOrder_.end(),
            [this](std::size_t lhs, std::size_t rhs) {
              if (flowPointLookupKeyLess(flowPoints[lhs], flowPoints[rhs]))
                return true;
              if (flowPointLookupKeyLess(flowPoints[rhs], flowPoints[lhs]))
                return false;
              return lhs < rhs;
            });
}

std::optional<SourceFlowEnvironment>
SourceControlFlowFunctionResult::beforeEnvironment(
    const SourceFlowPoint &point) const {
  if (!point.beforeReachable())
    return std::nullopt;
  if (!flowStateArena)
    throw std::logic_error("reachable flow point has no result arena");
  return SourceFlowEnvironment{flowStateArena.get(), point.before_};
}

std::optional<SourceFlowEnvironment>
SourceControlFlowFunctionResult::afterEnvironment(
    const SourceFlowPoint &point) const {
  if (!point.afterReachable())
    return std::nullopt;
  if (!flowStateArena)
    throw std::logic_error("reachable flow point has no result arena");
  return SourceFlowEnvironment{flowStateArena.get(), point.after_};
}

std::optional<SourceBindingFlowFact>
SourceControlFlowFunctionResult::findBefore(
    const SourceFlowPoint &point, BindingId binding) const {
  if (!point.beforeReachable())
    return std::nullopt;
  if (!flowStateArena)
    throw std::logic_error("reachable flow point has no result arena");
  return flowStateArena->find(point.before_, binding);
}

std::optional<SourceBindingFlowFact>
SourceControlFlowFunctionResult::findAfter(
    const SourceFlowPoint &point, BindingId binding) const {
  if (!point.afterReachable())
    return std::nullopt;
  if (!flowStateArena)
    throw std::logic_error("reachable flow point has no result arena");
  return flowStateArena->find(point.after_, binding);
}

bool operator==(const SourceFlowEnvironment &lhs,
                const SourceFlowEnvironment &rhs) {
  if (lhs.arena_ == rhs.arena_ && lhs.state_ == rhs.state_)
    return true;
  return lhs.bindings() == rhs.bindings();
}

std::size_t SourceControlFlowFunctionResult::estimatedRetainedBytes() const {
  return flowPointLookupOrder_.capacity() * sizeof(std::size_t) +
         (flowStateArena == nullptr
              ? 0
              : flowStateArena->estimatedRetainedBytes());
}

namespace {

// Pointer-based join/well-formedness cores: the public header exposes only
// reference-taking (production) and explicitly named ...IntrinsicOnly
// forms; the analyzer machinery itself forwards its validated mode through
// these internal entries.
[[nodiscard]] bool isSourceFlowEnvironmentWellFormedImpl(
    const SourceFlowEnvironment &environment,
    const SourceProgramTypeContext *typeContext,
    Qv006ResearchCallSite callSite = Qv006ResearchCallSite::Direct,
    bool allowCertificate = true);
[[nodiscard]] std::optional<SourceFlowEnvironment>
joinSourceFlowEnvironmentsImpl(const SourceFlowEnvironment &lhs,
                               const SourceFlowEnvironment &rhs,
                               const SourceProgramTypeContext *typeContext);
[[nodiscard]] SourceNormalFlow
joinSourceNormalFlowsImpl(const SourceNormalFlow &lhs,
                          const SourceNormalFlow &rhs,
                          const SourceProgramTypeContext *typeContext);

[[nodiscard]] bool earlier(SourceSpan lhs, SourceSpan rhs) {
  return lhs.begin.offset < rhs.begin.offset;
}

[[nodiscard]] SourceAbsentCauseSummary cause(SourceAbsentCause value,
                                             SourceSpan witness) {
  SourceAbsentCauseSummary result;
  result.bits = static_cast<std::uint8_t>(value);
  if (value == SourceAbsentCause::NeverInitialized)
    result.neverInitializedWitness = witness;
  else
    result.movedFromWitness = witness;
  return result;
}

[[nodiscard]] std::optional<SourceSpan>
earliest(std::optional<SourceSpan> lhs, std::optional<SourceSpan> rhs) {
  if (!lhs.has_value())
    return rhs;
  if (!rhs.has_value())
    return lhs;
  return earlier(*rhs, *lhs) ? rhs : lhs;
}

[[nodiscard]] SourceAbsentCauseSummary
joinCauses(const SourceAbsentCauseSummary &lhs,
           const SourceAbsentCauseSummary &rhs) {
  return SourceAbsentCauseSummary{
      static_cast<std::uint8_t>(lhs.bits | rhs.bits),
      earliest(lhs.neverInitializedWitness, rhs.neverInitializedWitness),
      earliest(lhs.movedFromWitness, rhs.movedFromWitness)};
}

[[nodiscard]] SourceOwnershipFlowState
joinOwnership(SourceOwnershipFlowState lhs, SourceOwnershipFlowState rhs) {
  if (lhs == rhs)
    return lhs;
  if (lhs == SourceOwnershipFlowState::NotApplicable ||
      rhs == SourceOwnershipFlowState::NotApplicable)
    return SourceOwnershipFlowState::NotApplicable;
  return SourceOwnershipFlowState::MaybeOwned;
}

[[nodiscard]] CallCapabilityValidity
joinCapabilityValidity(CallCapabilityValidity lhs,
                       CallCapabilityValidity rhs) {
  if (lhs == rhs)
    return lhs;
  return CallCapabilityValidity::MaybeExpiredConsumedRoot;
}

} // namespace

std::optional<SourceFlowEnvironment>
FlowStateArena::join(const SourceFlowEnvironment &lhs,
                     const SourceFlowEnvironment &rhs) {
  if (lhs.arena_ != this || rhs.arena_ != this)
    return std::nullopt;
  const auto leftState = checked(states_, lhs.state_.value(), "FlowStateId");
  const auto rightState = checked(states_, rhs.state_.value(), "FlowStateId");
  const auto leftDomain =
      checked(domains_, leftState.domain.value(), "DomainId");
  const auto rightDomain =
      checked(domains_, rightState.domain.value(), "DomainId");
  if (leftDomain.active != rightDomain.active)
    return std::nullopt;
  if (lhs.state_ == rhs.state_) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::qv006ProvenanceCounts[static_cast<std::size_t>(
          FlowStateValidationOrigin::JoinExistingLhs)];
    return lhs;
  }

  SourceFlowEnvironment result = lhs;
  const auto leftPages =
      checked(roots_, leftState.root.value(), "StateRootId").pages;
  const auto rightPages =
      checked(roots_, rightState.root.value(), "StateRootId").pages;
  for (std::size_t pageIndex = 0; pageIndex < leftPages.size();
       ++pageIndex) {
    if (leftPages[pageIndex] == rightPages[pageIndex]) {
      continue;
    }
    const auto begin = pageIndex * factsPerPage;
    const auto end = std::min(schema_.size(), begin + factsPerPage);
    for (std::size_t index = begin; index < end; ++index) {
      const FlowSlot slot{static_cast<std::uint32_t>(index)};
      if (!isActive(leftDomain, slot))
        continue;
      const auto left = materializeFact(leftState, slot);
      const auto right = materializeFact(rightState, slot);
      const auto core = joinDataflowBindingFacts(left.core, right.core);
      if (!core.has_value())
        return std::nullopt;
      auto causes = joinCauses(left.absentCauses, right.absentCauses);
      if (core->init == InitState::Initialized)
        causes = {};
      set(result, SourceBindingFlowFact{
          *core, causes, left.declarationSpan,
          joinOwnership(left.ownership, right.ownership),
          joinIdentityStates(left.lifetimeRoot, right.lifetimeRoot),
          joinCapabilityValidity(left.capabilityValidity,
                                 right.capabilityValidity)},
          FlowStateValidationOrigin::JoinDerived);
    }
  }
  if (result == rhs) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::qv006ProvenanceCounts[static_cast<std::size_t>(
          FlowStateValidationOrigin::JoinExistingRhs)];
    return rhs;
  }
  return result;
}

namespace {

[[nodiscard]] DataflowEnvironment
coreEnvironment(const SourceFlowEnvironment &environment) {
  DataflowEnvironment result;
  const auto bindings = environment.bindings();
  result.bindings.reserve(bindings.size());
  for (const auto &binding : bindings)
    result.bindings.push_back(binding.core);
  return result;
}

[[nodiscard]] std::optional<SourceBindingFlowFact>
find(SourceFlowEnvironment &environment, BindingId binding) {
  return environment.find(binding);
}

[[nodiscard]] std::optional<SourceBindingFlowFact>
find(const SourceFlowEnvironment &environment, BindingId binding) {
  return environment.find(binding);
}

// Struct v0 Closure S4: parameter type spellings resolve through the ONE
// shared authoritative route (builtin table OR finalized nominal namespace).
// A null context keeps the legacy builtin-only evidence path; nominal
// spellings then resolve to nothing and the entry binding is omitted
// (the formation/evaluator signature diagnostics own the message).
[[nodiscard]] std::optional<SemanticType>
resolveType(const SourceTypeReferenceSyntax &type,
            const SourceProgramTypeContext *typeContext) {
  if (typeContext != nullptr)
    return typeContext->resolveTypeSpelling(type.spelling);
  const auto builtin = resolveBuiltinTypeSpelling(type.spelling);
  if (!builtin.has_value())
    return std::nullopt;
  return SemanticType::builtin(*builtin);
}

struct Value {
  SourceFlowValueType type = SourceFlowValueType::unit();
  std::optional<BindingId> sourceBinding;
  IdentityState value = IdentityState::unknown();
  IdentityState lifetimeRoot = IdentityState::unknown();
  CallArgumentOwnership ownership = CallArgumentOwnership::Owned;
  bool ownsCleanupResponsibility = false;
  bool temporary = true;
  CallCapabilityValidity capabilityValidity = CallCapabilityValidity::Valid;
  // DualJ STEP236-AFRESH: the semantic authority witness (proof
  // artifact) produced by the same flow analysis that produced this
  // value. The abstract world carries no fabricated ValueInstanceIds.
  ArgumentAuthorityWitness authorityWitness =
      ArgumentAuthorityWitness::evaluationOwned();
};

struct Effect {
  SourceNormalFlow normal;
  std::optional<Value> value;
  std::vector<SourceAbruptFlow> abrupt;
  SourceFlowCompleteness completeness = SourceFlowCompleteness::Complete;
  std::vector<semantics::FunctionResultAlternative> resultAlternatives;
};

// F7-7R1 research taxonomy. Values are stable counter indices in
// PerfDetail; they are not source semantics and never select a result.
enum class ProjectCallSite : std::uint8_t {
  ResultHandlerBranch,
  IfThen,
  IfElse,
  DiscardBlock,
  LoopFallthroughBackedge,
  LoopContinueBackedge,
  WhileFalseExit,
  LoopBreakExit,
};

enum class ProjectAnalysisPhase : std::uint8_t {
  Ordinary,
  Probe,
  Stable,
};

struct ProjectIdentityCensus {
  std::set<std::uint32_t> sourceStates;
  std::set<std::uint32_t> targetStates;
  std::set<std::uint32_t> targetDomains;
  std::set<std::pair<std::uint32_t, std::uint32_t>> sourceTargetPairs;
  std::set<std::tuple<std::uint32_t, std::uint32_t, std::uint8_t,
                      std::uint8_t, std::uint8_t, std::uint64_t,
                      std::uint64_t>>
      completeKeys;
  std::set<std::uint64_t> lexicalExitScopes;
};

[[nodiscard]] SourceFlowCompleteness
mergeCompleteness(SourceFlowCompleteness lhs, SourceFlowCompleteness rhs) {
  return static_cast<std::uint8_t>(lhs) >= static_cast<std::uint8_t>(rhs) ? lhs
                                                                          : rhs;
}

void appendAbrupt(std::vector<SourceAbruptFlow> &destination,
                  std::vector<SourceAbruptFlow> source) {
  destination.insert(destination.end(), std::make_move_iterator(source.begin()),
                     std::make_move_iterator(source.end()));
}

[[nodiscard]] bool sameSourceEnvironment(const SourceFlowEnvironment &lhs,
                                         const SourceFlowEnvironment &rhs) {
  return lhs == rhs;
}

[[nodiscard]] bool ownershipSubsumes(SourceOwnershipFlowState general,
                                     SourceOwnershipFlowState specific) {
  return general == specific ||
         (general == SourceOwnershipFlowState::MaybeOwned &&
          (specific == SourceOwnershipFlowState::Borrowed ||
           specific == SourceOwnershipFlowState::Owned));
}

[[nodiscard]] bool
sourceEnvironmentSubsumes(const SourceFlowEnvironment &general,
                          const SourceFlowEnvironment &specific) {
  if (!dataflowEnvironmentSubsumes(coreEnvironment(general),
                                   coreEnvironment(specific)))
    return false;
  for (const auto &specificFact : specific.bindings()) {
    const auto generalFact = find(general, specificFact.core.binding);
    if (!generalFact.has_value() ||
        (generalFact->absentCauses.bits | specificFact.absentCauses.bits) !=
            generalFact->absentCauses.bits ||
        !ownershipSubsumes(generalFact->ownership, specificFact.ownership) ||
        (generalFact->capabilityValidity !=
             CallCapabilityValidity::MaybeExpiredConsumedRoot &&
         generalFact->capabilityValidity !=
             specificFact.capabilityValidity))
      return false;
  }
  return true;
}

[[nodiscard]] std::vector<BindingId>
flowBindingsForCallable(const SourceLexicalResolutionResult &lexical,
                        LexicalCallableId callable) {
  std::vector<BindingId> result;
  for (const auto &declaration : lexical.declarations)
    if (declaration.callableOwner == callable &&
        declaration.binding.has_value())
      result.push_back(*declaration.binding);
  // Invalid/unavailable capture paths can still carry a resolved outer
  // BindingId into this callable. The old fail-closed analysis may construct a
  // conservative fact before emitting its diagnostic, so the immutable schema
  // must cover the full callable-use universe, not only owned declarations.
  for (const auto &resolution : lexical.resolutionRecords())
    if (resolution.callableOwner == callable && resolution.binding.has_value())
      result.push_back(*resolution.binding);
  return result;
}

void appendAuthoritySourceBindings(const ArgumentAuthorityWitness &witness,
                                   std::vector<BindingId> &bindings) {
  if (witness.sourceBinding.has_value())
    bindings.push_back(*witness.sourceBinding);
  if (witness.rootAuthority)
    appendAuthoritySourceBindings(*witness.rootAuthority, bindings);
}

[[nodiscard]] CallCallerBindingState
callerStateForFlowFact(const SourceBindingFlowFact &fact) {
  const auto ownership =
      fact.ownership == SourceOwnershipFlowState::Borrowed
          ? CallArgumentOwnership::Borrowed
          : fact.ownership == SourceOwnershipFlowState::MaybeOwned
                ? CallArgumentOwnership::Unknown
                : CallArgumentOwnership::Owned;
  return CallCallerBindingState{
      fact.core.binding, fact.core.type, fact.core.init, fact.core.identity,
      fact.lifetimeRoot, ownership,
      fact.ownership == SourceOwnershipFlowState::Owned,
      fact.capabilityValidity};
}

class FunctionAnalyzer {
public:
  FunctionAnalyzer(const SourceLexicalResolutionResult &lexical,
                   const SourceControlFlowAuthority &authority,
                   const SourceSyntaxNode &function,
                   const SourceLexicalCallableRecord &callable,
                   const semantics::CanonicalCallableContract *declared,
                   const SourceNominalConstructionResolution *constructions,
                   const SourceProgramTypeContext *typeContext,
                   SourceAuthorityObservationRecorder *observationRecorder)
      : lexical_(lexical), authority_(authority), function_(function),
        callable_(callable), declared_(declared),
        constructions_(constructions), typeContext_(typeContext),
        observationRecorder_(observationRecorder),
        arena_(std::make_shared<FlowStateArena>(
            flowBindingsForCallable(lexical, callable.id),
            typeContext != nullptr
                ? typeContext->flowValidationAuthority()
                : SourceFlowValidationAuthority::intrinsicOnly(),
            callable.id.value())) {
    collectLoopTargets(function_);
    if (tool::PerfDetail::projectResearchEnabled())
      projectIdentityCensus_ = std::make_unique<ProjectIdentityCensus>();
    result_.callable = callable_.id;
    result_.span = function_.span;
    result_.flowStateArena = arena_;
  }

  // Phase 5B.2-R: the unified type-semantics query of the abstract
  // solver. The authoritative program type context (builtins +
  // finalized nominals) wins when present; otherwise intrinsic
  // builtin-only semantics. Unavailable is never a permission and is
  // never guessed. The abstract solver never allocates concrete
  // ValueInstanceIds through these queries.
  [[nodiscard]] std::optional<TypeSemantics>
  typeSemantics(SemanticType type) const {
    if (typeContext_ != nullptr) {
      const auto semantics = typeContext_->typeSemantics(type);
      if (semantics.has_value())
        return semantics;
    }
    return intrinsicTypeSemantics(type);
  }

  // Cleanup-driven ownership classification. Unknown type semantics are
  // not a permission: an unresolvable type is conservatively treated as
  // requiring cleanup ownership tracking, never as cleanup-free.
  [[nodiscard]] SourceOwnershipFlowState
  cleanupOwnershipForType(
      SemanticType type,
      SourceOwnershipFlowState whenRequiresCleanup) const {
    const auto semantics = typeSemantics(type);
    const bool requiresCleanup =
        !semantics.has_value() || semantics->requiresCleanup;
    return requiresCleanup ? whenRequiresCleanup
                           : SourceOwnershipFlowState::NotApplicable;
  }

  // Assignment-mode query over a semantic type. Unknown/unavailable
  // type semantics never authorize either mode.
  [[nodiscard]] bool hasAssignmentMode(SemanticType type,
                                       AssignmentMode mode) const {
    const auto semantics = typeSemantics(type);
    return semantics.has_value() && semantics->assignmentMode == mode;
  }

  // Cleanup query for claiming cleanup authority. Unknown type
  // semantics are not a permission: they never authorize claiming
  // known cleanup behavior.
  [[nodiscard]] bool knownToRequireCleanup(SemanticType type) const {
    const auto semantics = typeSemantics(type);
    return semantics.has_value() && semantics->requiresCleanup;
  }

  // Conservative cleanup query for obligation installation: unknown
  // type semantics are treated as requiring cleanup, never as
  // cleanup-free.
  [[nodiscard]] bool conservativelyRequiresCleanup(
      SemanticType type) const {
    const auto semantics = typeSemantics(type);
    return !semantics.has_value() || semantics->requiresCleanup;
  }

  // A declared/formed canonical contract supplies the entry ownership
  // semantics for one parameter position: OwnershipTransferred (Consume)
  // means ownership crossed the boundary at entry and the body owns the
  // value with cleanup responsibility; anything else keeps the frozen
  // Borrow declaration semantics. PARAM-BOUNDARY-SURFACE: when no
  // contract supplies the fact, the contextual `consuming` modifier is
  // the declaration evidence (exactly like the parameter type is read
  // from syntax).
  [[nodiscard]] bool parameterIsConsumed(std::size_t position) const {
    const bool consumed =
        declared_ != nullptr && position < declared_->parameters().size()
            ? declared_->parameters()[position].boundaryOwnership ==
                  semantics::BoundaryOwnership::OwnershipTransferred
            : position < function_.parameters.size() &&
                  function_.parameters[position].consumingModifier;
    if (observationRecorder_ != nullptr)
      observationRecorder_->observeOwnParameterBoundaryOwnership(
          SourceAuthorityObservationPhase::Flow, function_.span, position,
          consumed ? semantics::BoundaryOwnership::OwnershipTransferred
                   : semantics::BoundaryOwnership::CallerRetains);
    return consumed;
  }

  [[nodiscard]] SourceControlFlowFunctionResult run() {
    std::vector<SourceBindingFlowFact> entryFacts;
    for (std::size_t position = 0; position < function_.parameters.size();
         ++position) {
      const auto &parameter = function_.parameters[position];
      const auto *declaration = declarationAt(
          parameter.span, SourceLexicalDeclarationKind::Parameter);
      if (declaration == nullptr || !declaration->binding.has_value() ||
          !parameter.type.has_value())
        continue;
      const auto type = resolveType(*parameter.type, typeContext_);
      if (!type.has_value())
        continue;
      entryFacts.push_back(SourceBindingFlowFact{
          DataflowBindingFact{*declaration->binding, *type,
                              InitState::Initialized, IdentityState::unknown()},
          {},
          declaration->span,
          cleanupOwnershipForType(
              *type,
              parameterIsConsumed(position)
                  ? SourceOwnershipFlowState::Owned
                  : SourceOwnershipFlowState::Borrowed),
          IdentityState::unknown(), CallCapabilityValidity::Valid});
    }
    auto entry = arena_->environment(std::move(entryFacts));
    auto body = function_.children.empty()
                    ? unavailable(SourceNormalFlow::reachable(entry))
                    : analyze(*function_.children.front(),
                              SourceNormalFlow::reachable(entry), true);
    tool::PerfDetail::Timer materializationTimer(
        tool::PerfDetail::flowResultMaterializationNs);
    std::optional<BindingId> stagedTail;
    if (body.normal.reachable() && body.value.has_value() &&
        body.value->sourceBinding.has_value() &&
        body.value->type.kind == SourceFlowValueTypeKind::Mvm &&
        hasAssignmentMode(*body.value->type.mvmType,
                          AssignmentMode::Move)) {
      const auto source =
          find(*body.normal.environment, *body.value->sourceBinding);
      if (source.has_value() &&
          source->ownership == SourceOwnershipFlowState::Owned) {
        stagedTail = body.value->sourceBinding;
        cleanup(SourceCleanupFlowActionKind::StageCurrentResult,
                SourceCleanupFlowEdgeKind::Normal, *stagedTail, function_.span);
      } else if (source.has_value() &&
                 source->ownership == SourceOwnershipFlowState::MaybeOwned) {
        diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
                 function_.span,
                 "path-dependent borrowed/owned result transfer is unavailable",
                 source->core.binding);
        body.completeness = SourceFlowCompleteness::Unavailable;
      }
    }
    if (body.normal.reachable()) {
      for (const auto &binding : body.normal.environment->bindings()) {
        if (binding.core.binding == stagedTail)
          continue;
        cleanupOwnedCurrent(SourceCleanupFlowActionKind::DischargeCurrent,
                            SourceCleanupFlowEdgeKind::ScopeExit, binding,
                            function_.span);
      }
    }
    result_.normal = body.normal;
    result_.abrupt = body.abrupt;
    result_.completeness = body.completeness;
    // This producer is purely abstract and is forbidden to allocate semantic
    // values. Keep the certificate explicit in the public result.
    result_.valueInstanceAllocations = 0;
    result_.finalizeFlowPointLookup();
    if (projectIdentityCensus_) {
      tool::PerfDetail::projectUniqueSourceStates +=
          projectIdentityCensus_->sourceStates.size();
      tool::PerfDetail::projectUniqueTargetStates +=
          projectIdentityCensus_->targetStates.size();
      tool::PerfDetail::projectUniqueTargetDomains +=
          projectIdentityCensus_->targetDomains.size();
      tool::PerfDetail::projectUniqueSourceTargetPairs +=
          projectIdentityCensus_->sourceTargetPairs.size();
      tool::PerfDetail::projectUniqueCompleteKeys +=
          projectIdentityCensus_->completeKeys.size();
      tool::PerfDetail::projectUniqueLexicalExitScopes +=
          projectIdentityCensus_->lexicalExitScopes.size();
    }
    return std::move(result_);
  }

private:
  void collectLoopTargets(const SourceSyntaxNode &node) {
    if (node.kind == SourceSyntaxKind::For ||
        node.kind == SourceSyntaxKind::While)
      loopTargets_.push_back(
          {node.span, SourceLoopTargetId{loopTargets_.size() + 1}});
    for (const auto &child : node.children)
      collectLoopTargets(*child);
  }

  [[nodiscard]] SourceLoopTargetId loopTarget(SourceSpan span) const {
    for (const auto &item : loopTargets_)
      if (item.first == span)
        return item.second;
    return SourceLoopTargetId{0};
  }

  [[nodiscard]] const SourceLexicalDeclarationRecord *
  declarationAt(SourceSpan span, SourceLexicalDeclarationKind kind) const {
    for (const auto &declaration : lexical_.declarations)
      if (declaration.span == span && declaration.kind == kind &&
          declaration.callableOwner == callable_.id)
        return &declaration;
    return nullptr;
  }

  [[nodiscard]] std::optional<LexicalScopeId>
  lexicalScope(SourceSpan span, SourceLexicalScopeKind kind) const {
    for (const auto &scope : lexical_.scopes)
      if (scope.span == span && scope.kind == kind &&
          scope.callableOwner == callable_.id)
        return scope.id;
    return std::nullopt;
  }

  [[nodiscard]] const SourceLexicalResolutionRecord *
  resolution(const SourceSyntaxNode &node, SourceLexicalUseKind kind) const {
    return lexical_.findResolution(node.nameSpan.value_or(node.span), kind);
  }

  void diagnose(SourceControlFlowDiagnosticKind kind, SourceSpan span,
                std::string message,
                std::optional<BindingId> binding = std::nullopt) {
    if (!record_)
      return;
    result_.diagnostics.push_back(
        SourceControlFlowDiagnostic{kind, span, std::move(message), binding});
  }

  void cleanup(SourceCleanupFlowActionKind action,
               SourceCleanupFlowEdgeKind edge, BindingId binding,
               SourceSpan span,
               std::optional<BindingId> destination = std::nullopt,
               std::optional<SourceLoopTargetId> target = std::nullopt,
               SourceCleanupGuardKind guard = SourceCleanupGuardKind::Always) {
    if (!record_)
      return;
    result_.cleanup.push_back(SourceCleanupFlowAction{
        action, guard, edge, binding, destination, target, span});
  }

  void cleanupOwnedCurrent(SourceCleanupFlowActionKind action,
                           SourceCleanupFlowEdgeKind edge,
                           const SourceBindingFlowFact &binding,
                           SourceSpan span) {
    const auto guard = classifySourceOwnedCurrentCleanupGuard(
        binding, typeSemantics(binding.core.type));
    if (!guard.has_value())
      return;
    cleanup(action, edge, binding.core.binding, span, std::nullopt,
            std::nullopt, *guard);
  }

  void point(const SourceSyntaxNode &node, const SourceNormalFlow &before,
             const SourceNormalFlow &after) {
    if (!record_)
      return;
    result_.appendFlowPoint(node.kind, node.span, before, after);
  }

  [[nodiscard]] Effect unavailable(SourceNormalFlow normal) {
    return Effect{std::move(normal),
                  std::nullopt,
                  {},
                  SourceFlowCompleteness::Unavailable};
  }

  [[nodiscard]] ProjectAnalysisPhase projectAnalysisPhase() const {
    if (!record_)
      return ProjectAnalysisPhase::Probe;
    return stablePassDepth_ == 0 ? ProjectAnalysisPhase::Ordinary
                                 : ProjectAnalysisPhase::Stable;
  }

  [[nodiscard]] SourceFlowEnvironment project(
      const SourceFlowEnvironment &source, const SourceFlowEnvironment &domain,
      SourceSpan exitSpan, ProjectCallSite callSite,
      std::optional<LexicalScopeId> lexicalExitScope = std::nullopt,
      SourceCleanupFlowEdgeKind edge = SourceCleanupFlowEdgeKind::ScopeExit) {
    using Clock = std::chrono::steady_clock;
    const bool detail = tool::PerfDetail::enabled();
    const bool research = tool::PerfDetail::projectResearchEnabled();
    const bool shadow = tool::PerfDetail::projectShadowEnabled();
    const auto mode = sourceScopeProjectionMode();
    if (detail) {
      ++tool::PerfDetail::flowProjectCalls;
      ++tool::PerfDetail::projectQueries;
      if (mode == SourceScopeProjectionMode::Verify)
        ++tool::PerfDetail::projectVerifyExecutions;
    }

    const auto phase = research ? projectAnalysisPhase()
                                : ProjectAnalysisPhase::Ordinary;
    const auto siteIndex = static_cast<std::size_t>(callSite);
    const auto phaseIndex = static_cast<std::size_t>(phase);
    const auto edgeIndex = static_cast<std::size_t>(edge);
    if (research) {
      ++tool::PerfDetail::projectSiteCalls[siteIndex];
      ++tool::PerfDetail::projectPhaseCalls[phaseIndex];
      ++tool::PerfDetail::projectEdgeCalls[edgeIndex];
      if (source.sharesArenaWith(domain))
        ++tool::PerfDetail::projectSameArena;
      if (isSourceFlowProjectionIdentityNoop(source, domain))
        ++tool::PerfDetail::projectSameStateIdentity;
      if (source.domainId() == domain.domainId())
        ++tool::PerfDetail::projectSameDomainIdentity;
      projectIdentityCensus_->sourceStates.insert(source.stateId().value());
      projectIdentityCensus_->targetStates.insert(domain.stateId().value());
      projectIdentityCensus_->targetDomains.insert(domain.domainId().value());
      projectIdentityCensus_->sourceTargetPairs.emplace(
          source.stateId().value(), domain.stateId().value());
      projectIdentityCensus_->completeKeys.emplace(
          source.stateId().value(), domain.stateId().value(),
          static_cast<std::uint8_t>(callSite),
          static_cast<std::uint8_t>(phase), static_cast<std::uint8_t>(edge),
          static_cast<std::uint64_t>(exitSpan.begin.offset),
          static_cast<std::uint64_t>(exitSpan.end.offset));
      if (lexicalExitScope.has_value())
        projectIdentityCensus_->lexicalExitScopes.insert(
            lexicalExitScope->value());
    }
    // Research identity bookkeeping above is not part of the authoritative
    // current-algorithm envelope. Shadow work below is likewise excluded.
    const auto projectStart = detail ? std::optional{Clock::now()}
                                     : std::nullopt;
    const auto fastStart = detail && mode != SourceScopeProjectionMode::Reference
                               ? std::optional{Clock::now()}
                               : std::nullopt;
    const bool identityNoop =
        isSourceFlowProjectionIdentityNoop(source, domain);
    if (detail && mode != SourceScopeProjectionMode::Reference) {
      if (identityNoop) {
        ++tool::PerfDetail::projectFastHits;
        tool::PerfDetail::projectFastNs +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - *fastStart)
                .count();
      } else {
        ++tool::PerfDetail::projectFastFallbacks;
      }
    }
    if (identityNoop && mode == SourceScopeProjectionMode::Fast) {
      if (projectStart.has_value()) {
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - *projectStart)
                .count();
        tool::PerfDetail::flowProjectNs += elapsed;
        if (research)
          tool::PerfDetail::projectSiteNs[siteIndex] += elapsed;
      }
      return source;
    }

    const bool verifyIdentityNoop =
        identityNoop && mode == SourceScopeProjectionMode::Verify;
    const auto verifyCleanupStart = result_.cleanup.size();
    const auto verifyDiagnosticStart = result_.diagnostics.size();
    if (detail)
      ++tool::PerfDetail::projectReferenceExecutions;
    const auto fallbackStart =
        detail && !identityNoop &&
                mode != SourceScopeProjectionMode::Reference
            ? std::optional{Clock::now()}
            : std::nullopt;

    SourceFlowEnvironment result = [&] {
      const auto start = research ? std::optional{Clock::now()} : std::nullopt;
      SourceFlowEnvironment copy = source;
      if (start.has_value())
        tool::PerfDetail::projectSourceCopyNs +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - *start)
                .count();
      return copy;
    }();
    const auto domainBindings = [&] {
      const auto start = research ? std::optional{Clock::now()} : std::nullopt;
      auto bindings = domain.bindings();
      if (start.has_value()) {
        ++tool::PerfDetail::projectDomainMaterializeCalls;
        tool::PerfDetail::projectDomainMaterializedBindings += bindings.size();
        tool::PerfDetail::projectDomainMaterializeNs +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - *start)
                .count();
      }
      return bindings;
    }();
    std::vector<BindingId> retained;
    retained.reserve(domainBindings.size());
    std::vector<SourceBindingFlowFact> shadowFacts;
    if (shadow)
      shadowFacts.reserve(domainBindings.size());
    std::uint64_t preserved = 0;
    std::uint64_t missing = 0;
    std::uint64_t typeMismatch = 0;
    const auto diagnosticStart = result_.diagnostics.size();
    {
      const auto start = research ? std::optional{Clock::now()} : std::nullopt;
      for (const auto &wanted : domainBindings) {
        retained.push_back(wanted.core.binding);
        if (research)
          ++tool::PerfDetail::projectWantedFindCalls;
        const auto present = find(source, wanted.core.binding);
        if (!present.has_value()) {
          ++missing;
          const auto diagnosticTimer =
              research ? std::optional{Clock::now()} : std::nullopt;
          diagnose(SourceControlFlowDiagnosticKind::MissingVisibleBinding,
                   exitSpan, "visible BindingId is absent from predecessor",
                   wanted.core.binding);
          if (diagnosticTimer.has_value())
            tool::PerfDetail::projectDiagnosticNs +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    Clock::now() - *diagnosticTimer)
                    .count();
          result.set(wanted);
        } else if (present->core.type != wanted.core.type) {
          ++typeMismatch;
          const auto diagnosticTimer =
              research ? std::optional{Clock::now()} : std::nullopt;
          diagnose(SourceControlFlowDiagnosticKind::EnvironmentTypeMismatch,
                   exitSpan, "one BindingId has inconsistent flow types",
                   wanted.core.binding);
          if (diagnosticTimer.has_value())
            tool::PerfDetail::projectDiagnosticNs +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    Clock::now() - *diagnosticTimer)
                    .count();
          result.set(wanted);
        } else {
          ++preserved;
          if (shadow)
            shadowFacts.push_back(*present);
        }
      }
      if (start.has_value())
        tool::PerfDetail::projectWantedLoopNs +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - *start)
                .count();
    }

    const auto sourceBindings = [&] {
      const auto start = research ? std::optional{Clock::now()} : std::nullopt;
      auto bindings = source.bindings();
      if (start.has_value()) {
        ++tool::PerfDetail::projectSourceMaterializeCalls;
        tool::PerfDetail::projectSourceMaterializedBindings += bindings.size();
        tool::PerfDetail::projectSourceMaterializeNs +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - *start)
                .count();
      }
      return bindings;
    }();
    std::vector<SourceBindingFlowFact> droppedFacts;
    bool sawRetained = false;
    bool droppedBeforeFirstRetained = false;
    bool gapAfterRetained = false;
    bool retainedContiguous = true;
    const auto cleanupStart = result_.cleanup.size();
    {
      const auto start = research ? std::optional{Clock::now()} : std::nullopt;
      for (const auto &candidate : sourceBindings) {
        if (research)
          ++tool::PerfDetail::projectDroppedFindCalls;
        const bool keep = find(domain, candidate.core.binding).has_value();
        if (research) {
          if (keep) {
            if (gapAfterRetained)
              retainedContiguous = false;
            sawRetained = true;
          } else if (sawRetained) {
            gapAfterRetained = true;
          } else {
            droppedBeforeFirstRetained = true;
          }
        }
        if (keep)
          continue;
        if (research)
          droppedFacts.push_back(candidate);
        const auto cleanupTimer =
            research ? std::optional{Clock::now()} : std::nullopt;
        cleanupOwnedCurrent(SourceCleanupFlowActionKind::DischargeCurrent,
                            edge, candidate, exitSpan);
        if (cleanupTimer.has_value()) {
          ++tool::PerfDetail::projectCleanupClassifyCalls;
          tool::PerfDetail::projectCleanupClassifyNs +=
              std::chrono::duration_cast<std::chrono::nanoseconds>(
                  Clock::now() - *cleanupTimer)
                  .count();
        }
      }
      if (start.has_value())
        tool::PerfDetail::projectDroppedLoopNs +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - *start)
                .count();
    }

    {
      const auto start = research ? std::optional{Clock::now()} : std::nullopt;
      result.project(retained);
      if (start.has_value())
        tool::PerfDetail::projectPublicationNs +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - *start)
                .count();
    }

    const auto authoritativeEnd = detail ? std::optional{Clock::now()}
                                         : std::nullopt;
    if (projectStart.has_value()) {
      const auto elapsed =
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              *authoritativeEnd - *projectStart)
              .count();
      tool::PerfDetail::flowProjectNs += elapsed;
      if (research)
        tool::PerfDetail::projectSiteNs[siteIndex] += elapsed;
    }

    if (fallbackStart.has_value())
      tool::PerfDetail::projectFallbackNs +=
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              *authoritativeEnd - *fallbackStart)
              .count();

    if (verifyIdentityNoop) {
      const auto fastFacts = source.bindings();
      const auto referenceFacts = result.bindings();
      const auto cleanupCount = result_.cleanup.size() - verifyCleanupStart;
      const auto diagnosticCount =
          result_.diagnostics.size() - verifyDiagnosticStart;
      const bool matches = result.sharesArenaWith(source) &&
                           result.stateId() == source.stateId() &&
                           referenceFacts == fastFacts && cleanupCount == 0 &&
                           diagnosticCount == 0;
      if (!matches) {
        if (detail)
          ++tool::PerfDetail::projectVerifyMismatches;
        std::cerr << "DUALJ_PROJECT_VERIFY_MISMATCH function="
                  << callable_.id.value() << " call_site=" << siteIndex
                  << " phase=" << phaseIndex << " edge=" << edgeIndex
                  << " source_arena="
                  << FlowValidationAccess::arenaIdentity(source)
                  << " domain_arena="
                  << FlowValidationAccess::arenaIdentity(domain)
                  << " source_state=" << source.stateId().value()
                  << " domain_state=" << domain.stateId().value()
                  << " domain_id=" << domain.domainId().value()
                  << " source_span_begin=" << function_.span.begin.offset
                  << " source_span_end=" << function_.span.end.offset
                  << " exit_span_begin=" << exitSpan.begin.offset
                  << " exit_span_end=" << exitSpan.end.offset
                  << " fast_state=" << source.stateId().value()
                  << " reference_state=" << result.stateId().value()
                  << " cleanup_count=" << cleanupCount
                  << " diagnostic_count=" << diagnosticCount << "\n";
        std::abort();
      }
    }

    if (!research)
      return verifyIdentityNoop ? source : result;

    const auto sourceSize = static_cast<std::uint64_t>(sourceBindings.size());
    const auto domainSize = static_cast<std::uint64_t>(domainBindings.size());
    const auto dropped = static_cast<std::uint64_t>(droppedFacts.size());
    const auto schemaSize =
        static_cast<std::uint64_t>(FlowValidationAccess::schemaSize(source));
    tool::PerfDetail::observeProjectSizes(sourceSize, domainSize, preserved,
                                          dropped, schemaSize);
    tool::PerfDetail::projectSiteSourceSum[siteIndex] += sourceSize;
    tool::PerfDetail::projectSiteDomainSum[siteIndex] += domainSize;
    tool::PerfDetail::projectSiteDroppedSum[siteIndex] += dropped;
    tool::PerfDetail::projectMissingRepairs += missing;
    tool::PerfDetail::projectTypeRepairs += typeMismatch;
    tool::PerfDetail::projectDiagnosticCandidates += missing + typeMismatch;
    tool::PerfDetail::projectDiagnosticsEmitted +=
        result_.diagnostics.size() - diagnosticStart;
    if (result.stateId() == source.stateId())
      ++tool::PerfDetail::projectOutputStateReused;
    else
      ++tool::PerfDetail::projectOutputStateNew;
    const bool semanticNoop = missing == 0 && typeMismatch == 0 && dropped == 0 &&
                              sourceSize == domainSize;
    if (semanticNoop)
      ++tool::PerfDetail::projectSemanticNoops;

    const auto dropBucket = dropped == 0   ? 0U
                            : dropped == 1 ? 1U
                            : dropped <= 4 ? 2U
                            : dropped <= 16 ? 3U
                            : dropped <= 64 ? 4U
                                            : 5U;
    ++tool::PerfDetail::projectDropHistogram[dropBucket];
    std::size_t ratioBucket = 0;
    if (dropped != 0 && sourceSize != 0) {
      const auto scaled = dropped * 100;
      ratioBucket = scaled <= sourceSize     ? 1
                    : scaled <= sourceSize * 5 ? 2
                    : scaled <= sourceSize * 25 ? 3
                    : scaled <= sourceSize * 50 ? 4
                                                : 5;
    }
    ++tool::PerfDetail::projectDropRatioHistogram[ratioBucket];

    bool retainedPrefix = false;
    bool retainedInterval = false;
    bool scattered = false;
    if (sawRetained) {
      retainedPrefix = retainedContiguous && !droppedBeforeFirstRetained;
      retainedInterval = retainedContiguous && droppedBeforeFirstRetained;
      scattered = !retainedContiguous;
    }
    const bool droppedSuffix = dropped != 0 && retainedPrefix;
    if (retainedPrefix)
      ++tool::PerfDetail::projectRetainedPrefix;
    if (droppedSuffix)
      ++tool::PerfDetail::projectDroppedSuffix;
    std::size_t geometry = 8;
    if (semanticNoop)
      geometry = 0;
    else if (dropped == 0)
      geometry = 1;
    else if (dropped == 1)
      geometry = 2;
    else if (droppedSuffix && dropped <= 4)
      geometry = 3;
    else if (droppedSuffix)
      geometry = 4;
    else if (retainedPrefix)
      geometry = 5;
    else if (retainedInterval)
      geometry = 6;
    else if (scattered)
      geometry = 7;
    ++tool::PerfDetail::projectGeometry[geometry];

    const auto emittedCleanup = result_.cleanup.size() - cleanupStart;
    tool::PerfDetail::projectCleanupEmitted += emittedCleanup;
    std::vector<SourceCleanupFlowAction> expectedCleanup;
    for (const auto &droppedFact : droppedFacts) {
      switch (droppedFact.core.init) {
      case InitState::Initialized:
        ++tool::PerfDetail::projectCleanupInitializedDrops;
        break;
      case InitState::Uninitialized:
        ++tool::PerfDetail::projectCleanupUninitializedDrops;
        break;
      case InitState::MaybeInitialized:
        ++tool::PerfDetail::projectCleanupMaybeInitializedDrops;
        break;
      }
      if (droppedFact.absentCauses.contains(SourceAbsentCause::MovedFrom))
        ++tool::PerfDetail::projectCleanupMovedDrops;
      if (droppedFact.capabilityValidity ==
          CallCapabilityValidity::ExpiredConsumedRoot)
        ++tool::PerfDetail::projectCleanupExpiredDrops;
      if (droppedFact.capabilityValidity ==
          CallCapabilityValidity::MaybeExpiredConsumedRoot)
        ++tool::PerfDetail::projectCleanupMaybeExpiredDrops;
      const auto guard = classifySourceOwnedCurrentCleanupGuard(
          droppedFact, typeSemantics(droppedFact.core.type));
      if (!guard.has_value())
        continue;
      ++tool::PerfDetail::projectCleanupCandidates;
      if (droppedFact.core.type.asNominal().has_value())
        ++tool::PerfDetail::projectCleanupNominalCandidates;
      if (record_)
        expectedCleanup.push_back(SourceCleanupFlowAction{
            SourceCleanupFlowActionKind::DischargeCurrent, *guard, edge,
            droppedFact.core.binding, std::nullopt, std::nullopt, exitSpan});
    }

    if (!shadow)
      return verifyIdentityNoop ? source : result;
    const auto shadowStart = Clock::now();
    const bool eligible = missing == 0 && typeMismatch == 0 &&
                          shadowFacts.size() == domainBindings.size();
    if (!eligible) {
      ++tool::PerfDetail::projectShadowFallback;
      tool::PerfDetail::projectShadowNs +=
          std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                               shadowStart)
              .count();
      return verifyIdentityNoop ? source : result;
    }
    ++tool::PerfDetail::projectShadowEligible;
    ++tool::PerfDetail::projectShadowComparisons;
    const auto authoritativeFacts = result.bindings();
    if (authoritativeFacts != shadowFacts) {
      ++tool::PerfDetail::projectShadowMismatches;
      std::cerr << "DUALJ_PROJECT_SHADOW_MISMATCH function="
                << callable_.id.value() << " source_state="
                << source.stateId().value() << " target_state="
                << domain.stateId().value() << " site=" << siteIndex
                << " phase=" << phaseIndex << " edge=" << edgeIndex << "\n";
      std::abort();
    }
    ++tool::PerfDetail::projectShadowCleanupComparisons;
    const auto actionEqual = [](const SourceCleanupFlowAction &lhs,
                                const SourceCleanupFlowAction &rhs) {
      return lhs.action == rhs.action && lhs.guard == rhs.guard &&
             lhs.edge == rhs.edge && lhs.binding == rhs.binding &&
             lhs.destination == rhs.destination &&
             lhs.loopTarget == rhs.loopTarget && lhs.span == rhs.span;
    };
    bool cleanupMatches = emittedCleanup == expectedCleanup.size();
    for (std::size_t index = 0;
         cleanupMatches && index < expectedCleanup.size(); ++index)
      cleanupMatches = actionEqual(result_.cleanup[cleanupStart + index],
                                   expectedCleanup[index]);
    if (!cleanupMatches) {
      ++tool::PerfDetail::projectShadowCleanupMismatches;
      std::cerr << "DUALJ_PROJECT_CLEANUP_SHADOW_MISMATCH function="
                << callable_.id.value() << " site=" << siteIndex
                << " phase=" << phaseIndex << " edge=" << edgeIndex << "\n";
      std::abort();
    }
    ++tool::PerfDetail::projectShadowDiagnosticComparisons;
    if (result_.diagnostics.size() != diagnosticStart) {
      ++tool::PerfDetail::projectShadowDiagnosticMismatches;
      std::cerr << "DUALJ_PROJECT_DIAGNOSTIC_SHADOW_MISMATCH function="
                << callable_.id.value() << " site=" << siteIndex << "\n";
      std::abort();
    }
    tool::PerfDetail::projectShadowNs +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                             shadowStart)
            .count();
    return verifyIdentityNoop ? source : result;
  }

  [[nodiscard]] Effect analyze(const SourceSyntaxNode &node,
                               SourceNormalFlow incoming, bool demanded) {
    const auto before = incoming;
    if (!incoming.reachable()) {
      point(node, before, incoming);
      Effect unreachable;
      unreachable.normal = std::move(incoming);
      return unreachable;
    }
    Effect result;
    switch (node.kind) {
    case SourceSyntaxKind::Sequence:
      result = analyzeSequence(node, std::move(incoming), demanded);
      break;
    case SourceSyntaxKind::If:
      result = analyzeIf(node, std::move(incoming), demanded);
      break;
    case SourceSyntaxKind::While:
    case SourceSyntaxKind::For:
      result = analyzeLoop(node, std::move(incoming));
      result.value = demanded && result.normal.reachable()
                         ? std::optional<Value>{Value{
                               SourceFlowValueType::unit(), std::nullopt}}
                         : std::nullopt;
      break;
    case SourceSyntaxKind::Return:
      result = analyzeReturn(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Break:
    case SourceSyntaxKind::Continue:
      result = analyzeLoopTransfer(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Assignment:
      result = analyzeAssignment(node, std::move(incoming));
      if (demanded && result.normal.reachable())
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::VariableDeclaration:
      result = analyzeDeclaration(node, std::move(incoming));
      if (demanded && result.normal.reachable())
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::ExactClassDeclaration:
      result = analyzeExactClassDeclaration(node, std::move(incoming));
      if (demanded && result.normal.reachable())
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::TypeObservation:
    case SourceSyntaxKind::TypePredicate:
      result = analyzeTypeObservation(node, std::move(incoming));
      break;
    case SourceSyntaxKind::CompoundAssignment:
      result = analyzeCompoundAssignment(node, std::move(incoming));
      if (demanded && result.normal.reachable())
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::IncrementStatement:
      result = analyzeIncrementStatement(node, std::move(incoming));
      if (demanded && result.normal.reachable())
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::Discard:
      result = analyzeDiscard(node, std::move(incoming), demanded);
      break;
    case SourceSyntaxKind::Try:
      result = analyzeTry(node, std::move(incoming));
      break;
    case SourceSyntaxKind::ResultHandler:
      result = analyzeResultHandler(node, std::move(incoming), demanded);
      break;
    case SourceSyntaxKind::ResultCase:
      diagnose(SourceControlFlowDiagnosticKind::AnalysisIncomplete, node.span,
               "handle case has no enclosing handler flow");
      result = unavailable(std::move(incoming));
      break;
    case SourceSyntaxKind::Function:
      result.normal = std::move(incoming);
      if (demanded)
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::IntegerLiteral:
      result.normal = std::move(incoming);
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::Int64), std::nullopt};
      break;
    case SourceSyntaxKind::FloatLiteral:
      result.normal = std::move(incoming);
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::Float64), std::nullopt};
      break;
    case SourceSyntaxKind::BoolLiteral:
      result.normal = std::move(incoming);
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::Bool), std::nullopt};
      break;
    case SourceSyntaxKind::StringLiteral:
      result.normal = std::move(incoming);
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::String), std::nullopt};
      break;
    // N2 Gate C: interpolated String.
    case SourceSyntaxKind::InterpolatedString:
      result = analyzeInterpolation(node, std::move(incoming));
      break;
    case SourceSyntaxKind::UnitLiteral:
      result.normal = std::move(incoming);
      result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::Identifier:
    case SourceSyntaxKind::MathematicalVariable:
      result = analyzeIdentifier(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Call:
      result = analyzeCall(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Unary:
      result = analyzeUnary(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Binary:
      result = analyzeBinary(node, std::move(incoming));
      break;
    case SourceSyntaxKind::MathematicalElementReference:
    case SourceSyntaxKind::MathematicalIterationReference:
    case SourceSyntaxKind::StructDeclaration:
      diagnose(SourceControlFlowDiagnosticKind::AnalysisIncomplete, node.span,
               "expression has no complete source flow authority");
      result = unavailable(std::move(incoming));
      break;
    case SourceSyntaxKind::Error:
      // TD-04 closure: an Error node is the parser's own placeholder for an
      // already-reported syntax primary. The flow stage derives no
      // independent information from it, so it stays silent instead of
      // cascading a completeness diagnostic per Error node.
      result = unavailable(std::move(incoming));
      break;
    // Phase 5B.2: the real construction flow model (category-sensitive:
    // Binding-source clauses modeled, non-Binding clauses unavailable).
    case SourceSyntaxKind::NominalConstruction:
      result = analyzeConstruction(node, std::move(incoming));
      break;
    // Struct v0 Closure S2: logical field projection.
    case SourceSyntaxKind::FieldAccess:
      result = analyzeFieldAccess(node, std::move(incoming));
      break;
    }
    if (!demanded && node.kind != SourceSyntaxKind::Sequence &&
        node.kind != SourceSyntaxKind::If)
      result.value.reset();
    point(node, before, result.normal);
    return result;
  }

  [[nodiscard]] Effect analyzeSequence(const SourceSyntaxNode &node,
                                       SourceNormalFlow incoming,
                                       bool demanded) {
    Effect result;
    result.normal = std::move(incoming);
    for (std::size_t index = 0; index < node.children.size(); ++index) {
      const bool final = index + 1 == node.children.size();
      auto item = analyze(*node.children[index], std::move(result.normal),
                          demanded && final);
      result.normal = std::move(item.normal);
      if (final)
        result.value = std::move(item.value);
      appendAbrupt(result.abrupt, std::move(item.abrupt));
      result.completeness =
          mergeCompleteness(result.completeness, item.completeness);
    }
    if (node.children.empty() && demanded)
      result.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return result;
  }

  [[nodiscard]] Effect analyzeIdentifier(const SourceSyntaxNode &node,
                                         SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    const auto *use = resolution(node, SourceLexicalUseKind::Identifier);
    if (use == nullptr || !use->binding.has_value()) {
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    const auto fact = find(*result.normal.environment, *use->binding);
    if (!fact.has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::MissingVisibleBinding,
               node.span, "resolved BindingId has no flow fact", *use->binding);
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    if (fact->core.init != InitState::Initialized) {
      const bool moved =
          fact->absentCauses.contains(SourceAbsentCause::MovedFrom);
      SourceControlFlowDiagnosticKind kind;
      if (fact->core.init == InitState::MaybeInitialized)
        kind = moved && !loopStack_.empty()
                   ? SourceControlFlowDiagnosticKind::LoopCarriedMovedValue
               : moved
                   ? SourceControlFlowDiagnosticKind::PossiblyMovedUse
                   : SourceControlFlowDiagnosticKind::PossiblyUninitializedUse;
      else
        kind = moved
                   ? SourceControlFlowDiagnosticKind::UseAfterMove
                   : SourceControlFlowDiagnosticKind::UseOfUninitializedBinding;
      diagnose(kind, node.span,
               moved ? "binding may not have a current value after Move"
                     : "binding is not definitely initialized",
               fact->core.binding);
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    if (fact->capabilityValidity != CallCapabilityValidity::Valid) {
      diagnose(SourceControlFlowDiagnosticKind::UseAfterConsume, node.span,
               "binding capability is rooted in a consumed value",
               fact->core.binding);
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    if (fact->core.declaredDomain.has_value() &&
        fact->core.exactClassPossibilities == ExactClassPossibilities::Both) {
      // Gate G: a definitely-present but class-unresolved ordinary read reuses
      // the existing Gate D classification-result representation. This is not
      // a union value and the declared protocol remains unchanged.
      result.resultAlternatives = {
          FunctionResultAlternative{
              FunctionResultValueType::mvm(MvmTypeKind::Rational),
              FunctionResultAlternativeRole::Normal, 0},
          FunctionResultAlternative{
              FunctionResultValueType::mvm(MvmTypeKind::Irrational),
              FunctionResultAlternativeRole::Normal, 1}};
      return result;
    }
    const auto ownership =
        fact->ownership == SourceOwnershipFlowState::Borrowed
            ? CallArgumentOwnership::Borrowed
            : fact->ownership == SourceOwnershipFlowState::MaybeOwned
                  ? CallArgumentOwnership::Unknown
                  : CallArgumentOwnership::Owned;
    // STEP236-AFRESH (abstract world): owned reads are direct source
    // authority (no fabricated identities); borrowed/unknown reads are
    // borrowed capabilities rooted in the binding's current authority.
    ArgumentAuthorityWitness witness;
    if (ownership == CallArgumentOwnership::Owned) {
      witness = ArgumentAuthorityWitness::directSource(fact->core.binding);
    } else {
      auto root = std::make_shared<ArgumentAuthorityWitness>(
          ArgumentAuthorityWitness::directSource(fact->core.binding));
      witness = ArgumentAuthorityWitness::borrowed(std::move(root));
    }
    auto readType = fact->core.type;
    if (fact->core.declaredDomain.has_value()) {
      if (fact->core.exactClassPossibilities ==
          ExactClassPossibilities::Rational)
        readType = MvmTypeKind::Rational;
      else if (fact->core.exactClassPossibilities ==
               ExactClassPossibilities::Irrational)
        readType = MvmTypeKind::Irrational;
    }
    result.value = Value{SourceFlowValueType::mvm(readType),
                         fact->core.binding, fact->core.identity,
                         fact->lifetimeRoot, ownership,
                         fact->ownership == SourceOwnershipFlowState::Owned,
                         false, fact->capabilityValidity,
                         std::move(witness)};
    return result;
  }

  [[nodiscard]] Effect analyzeTypeObservation(const SourceSyntaxNode &node,
                                              SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    if (node.children.size() != 1 ||
        (node.children.front()->kind != SourceSyntaxKind::Identifier &&
         node.children.front()->kind !=
             SourceSyntaxKind::MathematicalVariable)) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidTypeObservation,
               node.span,
               "type observation requires one stable lexical binding");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    const auto &root = *node.children.front();
    const auto *use = resolution(root, SourceLexicalUseKind::Identifier);
    if (use == nullptr || !use->binding.has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidTypeObservation,
               root.span, "type observation binding is unresolved");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    const auto fact = find(*result.normal.environment, *use->binding);
    if (!fact.has_value() || !fact->core.declaredDomain.has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidTypeObservation,
               root.span,
               "type observation requires a persistent exact-classification binding",
               *use->binding);
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    if (node.kind == SourceSyntaxKind::TypePredicate) {
      if (!node.typePattern.has_value() ||
          !resolveTypeObservationPattern(*node.typePattern).has_value()) {
        diagnose(SourceControlFlowDiagnosticKind::InvalidTypeObservation,
                 node.typePattern.has_value() ? node.typePattern->span
                                              : node.span,
                 "istype() pattern is not a supported static type pattern",
                 *use->binding);
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
      result.value = Value{SourceFlowValueType::mvm(MvmTypeKind::Bool),
                           std::nullopt};
      return result;
    }
    result.value = Value{SourceFlowValueType::mvm(MvmTypeKind::TypeInfo),
                         std::nullopt};
    return result;
  }

  [[nodiscard]] Effect analyzeUnary(const SourceSyntaxNode &node,
                                    SourceNormalFlow incoming) {
    auto result = analyze(*node.children[0], std::move(incoming), true);
    if (!result.normal.reachable() || !result.value.has_value())
      return result;
    if (node.text != "-" ||
        result.value->type.kind != SourceFlowValueTypeKind::Mvm ||
        !result.value->type.mvmType.has_value() ||
        (*result.value->type.mvmType != MvmTypeKind::Int64 &&
         *result.value->type.mvmType != MvmTypeKind::Float64)) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               "unary operand has no authorized scalar negation");
      result.completeness = SourceFlowCompleteness::Invalid;
      result.value.reset();
      return result;
    }
    result.value = Value{result.value->type, std::nullopt};
    return result;
  }

  [[nodiscard]] Effect analyzeBinary(const SourceSyntaxNode &node,
                                     SourceNormalFlow incoming) {
    auto lhs = analyze(*node.children[0], std::move(incoming), true);
    auto rhs = analyze(*node.children[1], std::move(lhs.normal), true);
    Effect result;
    result.normal = std::move(rhs.normal);
    appendAbrupt(result.abrupt, std::move(lhs.abrupt));
    appendAbrupt(result.abrupt, std::move(rhs.abrupt));
    result.completeness = mergeCompleteness(lhs.completeness, rhs.completeness);
    if (!result.normal.reachable() || !lhs.value.has_value() ||
        !rhs.value.has_value())
      return result;
    const bool comparison = node.text == "<" || node.text == "<=" ||
                            node.text == ">" || node.text == ">=" ||
                            node.text == "==" || node.text == "!=";
    const bool arithmetic = node.text == "+" || node.text == "-" ||
                            node.text == "*" || node.text == "/";
    // Numeric classification fork v0 (N1): when either operand is an
    // exact-real classification class, the NumericClassificationAuthority
    // — not the ordinary exact-type law — decides the outcome. The flow
    // lane stays permissive: it records the same unresolved-outcome
    // shape the nontrivial-call path produces (alternatives set, value
    // absent) and never diagnoses a demanded-use violation; the producer
    // lane is the rejecting authority.
    if (lhs.value->type.kind == SourceFlowValueTypeKind::Mvm &&
        rhs.value->type.kind == SourceFlowValueTypeKind::Mvm &&
        lhs.value->type.mvmType.has_value() &&
        rhs.value->type.mvmType.has_value() &&
        (isNumericClassificationClass(*lhs.value->type.mvmType) ||
         isNumericClassificationClass(*rhs.value->type.mvmType))) {
      const auto operation = [&node]()
          -> std::optional<NumericBinaryArithmeticOperator> {
        if (node.text == "+")
          return NumericBinaryArithmeticOperator::Add;
        if (node.text == "-")
          return NumericBinaryArithmeticOperator::Subtract;
        if (node.text == "*")
          return NumericBinaryArithmeticOperator::Multiply;
        // Division (partiality is a completion question) and comparisons
        // have no classification authority in v0.
        return std::nullopt;
      }();
      const auto verdict =
          operation.has_value()
              ? classifyNumericBinaryOperation(*operation,
                                               *lhs.value->type.mvmType,
                                               *rhs.value->type.mvmType)
              : std::nullopt;
      if (!verdict.has_value()) {
        diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType,
                 node.span,
                 "binary expression lacks an authorized flow/type transfer");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
      if (verdict->isOrdinary()) {
        result.value = Value{
            SourceFlowValueType::mvm(verdict->ordinaryType()), std::nullopt};
        return result;
      }
      // Genuine fork: mirror the nontrivial-call shape exactly — the two
      // NORMAL alternatives in frozen presentation order, no value.
      result.resultAlternatives = {
          FunctionResultAlternative{
              FunctionResultValueType::mvm(verdict->forkFirst()),
              FunctionResultAlternativeRole::Normal, 0},
          FunctionResultAlternative{
              FunctionResultValueType::mvm(verdict->forkSecond()),
              FunctionResultAlternativeRole::Normal, 1}};
      return result;
    }
    if (lhs.value->type != rhs.value->type ||
        lhs.value->type.kind != SourceFlowValueTypeKind::Mvm ||
        (!comparison && !arithmetic)) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               "binary expression lacks an authorized flow/type transfer");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    const auto type = *lhs.value->type.mvmType;
    // String v0 has NO operators: concatenation and comparisons are
    // deliberately not implemented, and they fail closed here as
    // ordinary source-level operand-type errors.
    if (type == MvmTypeKind::String) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               "String has no binary operators in v0");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    // 0.0.3 comparison authority (DLR operator matrix): comparisons are
    // authorized only for Int64/Float64 (executable) and Bool/
    // VectorFloat64/nominal Struct (language-valid, NotExec). Float32
    // and TypeInfo have NO comparison operators; like String, they fail
    // closed as ordinary source-level operand-type errors rather than
    // leaking a never-executable Valid verdict.
    if (type == MvmTypeKind::Float32 || type == MvmTypeKind::TypeInfo) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               type == MvmTypeKind::Float32
                   ? "Float32 has no comparison operators in v0"
                   : "TypeInfo has no comparison operators in v0");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    if (comparison)
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::Bool), std::nullopt};
    else if (type == MvmTypeKind::Int64 || type == MvmTypeKind::Float64)
      result.value = Value{lhs.value->type, std::nullopt};
    else {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               "arithmetic operands have no authorized scalar operation");
      result.completeness = SourceFlowCompleteness::Invalid;
    }
    return result;
  }

  // Phase 5B.2 + Struct v0 Closure S1: the flow model of ONE real
  // construction expression over the ordinary-expression RHS domain.
  // Model A order is preserved: the ACTUAL RHS node is analyzed at its
  // own node (ordinary use checks, flow points), then the construction
  // applies its own field transfer law. Named sources mark MovedFrom
  // exactly like assignment; evaluator-owned temporaries carry no
  // binding fact (the abstract solver NEVER allocates a concrete
  // ValueInstanceId and never fabricates a lexical binding).
  [[nodiscard]] Effect analyzeConstruction(const SourceSyntaxNode &node,
                                           SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    const auto *expr =
        constructions_ == nullptr
            ? nullptr
            : constructions_->findConstruction(&node);
    if (expr == nullptr) {
      result.completeness = SourceFlowCompleteness::Unavailable;
      return result; // defensive: construction-aware paths pass the
                     // resolution
    }
    if (!expr->valid) {
      // Front-end invalidity owns the canonical diagnostic; the flow
      // stays silent and unavailable.
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    for (std::size_t i = 0; i < expr->clauses.size(); ++i) {
      const auto &clause = expr->clauses[i];
      if (!result.normal.reachable()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      if (clause.initializerIndex >= node.children.size()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      const auto &rhs = *node.children[clause.initializerIndex];
      // Model A: the actual RHS is analyzed at its own node as an
      // ORDINARY expression (any syntax kind); divergence and abrupt
      // effects propagate through the ordinary Effect machinery.
      auto rhsEffect = analyze(rhs, std::move(result.normal), true);
      result.normal = std::move(rhsEffect.normal);
      appendAbrupt(result.abrupt, std::move(rhsEffect.abrupt));
      if (rhsEffect.completeness != SourceFlowCompleteness::Complete) {
        result.completeness = rhsEffect.completeness;
        return result;
      }
      if (!rhsEffect.value.has_value()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      // Field authority: the target field's type and semantics come
      // ONLY from the authoritative program type context (nominal field
      // types resolve through their finalized derived semantics).
      const auto fieldType = clauseFieldType(*expr, i);
      const auto fieldSemantics = typeSemantics(fieldType);
      if (!fieldSemantics.has_value()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      if (rhsEffect.value->type != SourceFlowValueType::mvm(fieldType)) {
        diagnose(SourceControlFlowDiagnosticKind::AssignmentTypeMismatch,
                 rhs.span, "field initializer has the wrong exact type");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
      if (fieldSemantics->assignmentMode == AssignmentMode::Move) {
        if (rhsEffect.value->sourceBinding.has_value()) {
          // Named source: the frozen assignment-like Move transition.
          const auto binding = *rhsEffect.value->sourceBinding;
          const auto fact = find(*result.normal.environment, binding);
          if (!fact.has_value() ||
              fact->ownership != SourceOwnershipFlowState::Owned) {
            diagnose(SourceControlFlowDiagnosticKind::
                         OwnershipTransferUnavailable,
                     rhs.span,
                     "Move construction requires a uniformly owned source",
                     binding);
            result.completeness = SourceFlowCompleteness::Unavailable;
            return result;
          }
          auto movedFact = *fact;
          movedFact.core.init = InitState::Uninitialized;
          movedFact.core.identity = IdentityState::none();
          movedFact.absentCauses =
              cause(SourceAbsentCause::MovedFrom, rhs.span);
          result.normal.environment->set(std::move(movedFact));
          cleanup(SourceCleanupFlowActionKind::TransferCurrent,
                  SourceCleanupFlowEdgeKind::Normal, binding, node.span);
        } else {
          // Evaluator-owned temporary: consumed by the Move field; no
          // binding fact exists to transition, and none is fabricated.
          if (rhsEffect.value->ownership != CallArgumentOwnership::Owned) {
            diagnose(SourceControlFlowDiagnosticKind::
                         OwnershipTransferUnavailable,
                     rhs.span,
                     "Move construction requires a uniformly owned "
                     "temporary source");
            result.completeness = SourceFlowCompleteness::Unavailable;
            return result;
          }
        }
      }
    }
    // Phase 5B.2-R: a fully supported construction produces a published
    // destinationless owned temporary. The abstract flow solver
    // represents it WITHOUT allocating a concrete ValueInstanceId:
    // exact nominal type, no source BindingId, unknown identity,
    // conservative cleanup ownership from the authoritative semantics.
    // Unsupported RHS categories keep their explicit unavailability
    // above; invalid front-end constructions stay silent-invalid; the
    // ambiguous zero-clause classification is unchanged.
    if (expr->target == nullptr) {
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    const auto nominalType =
        semantics::SemanticType::nominal(expr->target->instance);
    result.value = Value{SourceFlowValueType::mvm(nominalType),
                         std::nullopt,             // destinationless
                         IdentityState::unknown(), // no concrete identity
                         IdentityState::unknown(),
                         CallArgumentOwnership::Owned,
                         conservativelyRequiresCleanup(nominalType),
                         true, // temporary
                         CallCapabilityValidity::Valid};
    result.completeness = SourceFlowCompleteness::Complete;
    return result;
  }

  // Struct v0 Closure S2: the abstract flow model of a field-projection
  // expression. The full chain is flattened to ONE Binding-root Place;
  // the FieldPath is resolved against the authoritative program type
  // context and projected WITHOUT evaluating/copying any intermediate
  // field. NO concrete aggregate ValueInstance traversal and NO
  // concrete runtime child identity enters the abstract lattice.
  // Copy terminals yield an ordinary Owned Copy value; Move terminals
  // yield a Borrowed value (Field MoveOut == false); projection never
  // amplifies authority and never grants MoveOut.
  [[nodiscard]] Effect analyzeFieldAccess(const SourceSyntaxNode &node,
                                          SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);

    // Flatten the chain: base is the innermost expression; segments
    // are outermost-first field designators.
    std::vector<const SourceSyntaxNode *> segments;
    const SourceSyntaxNode *base = &node;
    while (base->kind == SourceSyntaxKind::FieldAccess) {
      segments.push_back(base);
      base = base->children.front().get();
    }
    // Flattening walks outermost-first; the path resolver consumes
    // segments outer-to-inner (the first field after the root first).
    std::reverse(segments.begin(), segments.end());
    if (base->kind != SourceSyntaxKind::Identifier) {
      diagnose(SourceControlFlowDiagnosticKind::FieldProjectionUnavailable,
               node.span,
               "field access requires a lexical Binding root");
      result.completeness = SourceFlowCompleteness::Unavailable;
      return result;
    }
    auto baseEffect = analyze(*base, std::move(result.normal), true);
    result.normal = std::move(baseEffect.normal);
    appendAbrupt(result.abrupt, std::move(baseEffect.abrupt));
    if (baseEffect.completeness != SourceFlowCompleteness::Complete)
      return result; // root unavailability keeps its own diagnostic
    if (!baseEffect.value.has_value() ||
        baseEffect.value->type.kind != SourceFlowValueTypeKind::Mvm ||
        !baseEffect.value->type.mvmType->asNominal().has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::FieldProjectionUnavailable,
               node.span, "field access requires a nominal-typed root");
      result.completeness = SourceFlowCompleteness::Unavailable;
      return result;
    }
    const auto rootType = *baseEffect.value->type.mvmType;
    if (typeContext_ == nullptr) {
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    const auto resolution =
        resolveSourceFieldPath(*typeContext_, rootType, segments);
    if (!resolution.has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::FieldProjectionUnavailable,
               node.span,
               "field path does not resolve against the authoritative "
               "nominal schema");
      result.completeness = SourceFlowCompleteness::Unavailable;
      return result;
    }
    const auto fieldSemantics = typeSemantics(resolution->terminalType);
    if (!fieldSemantics.has_value()) {
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    if (fieldSemantics->assignmentMode == AssignmentMode::Copy) {
      // STEP236-AFRESH: Copy terminal = independent evaluation-owned
      // value (the base binding is NOT its freshness authority — the
      // frozen S2 realization law, projected abstractly).
      result.value = Value{SourceFlowValueType::mvm(
                               resolution->terminalType),
                           std::nullopt, IdentityState::unknown(),
                           IdentityState::unknown(),
                           CallArgumentOwnership::Owned, false, true,
                           CallCapabilityValidity::Valid,
                           ArgumentAuthorityWitness::evaluationOwned()};
    } else {
      // STEP236-AFRESH: Move terminal = borrowed capability rooted in
      // the BASE binding's current authority (abstract: no fabricated
      // child identity; identity continuity unprovable and not
      // required).
      std::shared_ptr<ArgumentAuthorityWitness> fieldRoot;
      if (baseEffect.value.has_value() &&
          baseEffect.value->sourceBinding.has_value())
        fieldRoot = std::make_shared<ArgumentAuthorityWitness>(
            ArgumentAuthorityWitness::directSource(
                *baseEffect.value->sourceBinding));
      else
        fieldRoot = std::make_shared<ArgumentAuthorityWitness>(
            ArgumentAuthorityWitness::evaluationOwned());
      result.value = Value{SourceFlowValueType::mvm(
                               resolution->terminalType),
                           std::nullopt, IdentityState::unknown(),
                           IdentityState::unknown(),
                           CallArgumentOwnership::Borrowed, false, true,
                           CallCapabilityValidity::Valid,
                           ArgumentAuthorityWitness::borrowed(
                               std::move(fieldRoot))};
    }
    result.completeness = SourceFlowCompleteness::Complete;
    return result;
  }

  [[nodiscard]] static semantics::SemanticType
  clauseFieldType(const SourceNominalConstructionExpr &expr, std::size_t i) {
    if (expr.target == nullptr)
      return semantics::SemanticType::builtin(
          semantics::BuiltinTypeKind::Float64); // unreachable
    return expr.target->fields[i].type;
  }

  // N2 Gate C: interpolated String `$"..."`. Holes are ordinary
  // expressions analyzed strictly left-to-right; every hole must carry a
  // single printable Mvm value (the ONE printable domain, shared with
  // the print/println intrinsics). An unresolved-fork hole has no single
  // value: the flow lane stays permissive (Incomplete) and the producer
  // lane is the rejecting authority — interpolation NEVER eliminates a
  // fork implicitly. The interpolation result is an ordinary String.
  [[nodiscard]] Effect analyzeInterpolation(const SourceSyntaxNode &node,
                                            SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    for (const auto &child : node.children) {
      auto hole = analyze(*child, std::move(result.normal), true);
      result.normal = std::move(hole.normal);
      appendAbrupt(result.abrupt, std::move(hole.abrupt));
      result.completeness =
          mergeCompleteness(result.completeness, hole.completeness);
      if (!result.normal.reachable())
        return result;
      if (!hole.value.has_value()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      if (hole.value->type.kind != SourceFlowValueTypeKind::Mvm ||
          !hole.value->type.mvmType.has_value() ||
          !isPrintableV0(*hole.value->type.mvmType)) {
        diagnose(SourceControlFlowDiagnosticKind::CallArgumentMismatch,
                 child->span,
                 "interpolation hole type is not printable in v0");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
    }
    result.value =
        Value{SourceFlowValueType::mvm(MvmTypeKind::String), std::nullopt};
    return result;
  }

  [[nodiscard]] Effect analyzeCall(const SourceSyntaxNode &node,
                                   SourceNormalFlow incoming) {
    // Phase 5B.1-A + 5B.2: the ONE shared zero-clause classification
    // is authoritative here. ZeroFieldConstruction enters the real
    // construction flow model (5B.2); Ambiguous fails closed with the
    // canonical ambiguity diagnostic — no call resolution, no call
    // result.
    if (constructions_ != nullptr && node.children.empty()) {
      const auto classification = constructions_->classifyCallLike(node);
      if (classification ==
          SourceCallLikeClassification::ZeroFieldConstruction)
        return analyzeConstruction(node, std::move(incoming));
      if (classification == SourceCallLikeClassification::Ambiguous) {
        diagnose(SourceControlFlowDiagnosticKind::AmbiguousCallConstructionHead,
                 node.span,
                 "name resolves to both a callable and a nominal type; the "
                 "zero-argument form is ambiguous");
        Effect result;
        result.normal = std::move(incoming);
        result.completeness = SourceFlowCompleteness::Unavailable;
        return result;
      }
    }
    Effect result;
    result.normal = std::move(incoming);
    std::vector<Value> arguments;
    std::vector<FunctionResultValueType> types;
    // PARAM-BOUNDARY-SURFACE: per-slot acknowledgement facts, parallel
    // to `arguments`. The marker is inert during analysis — it is
    // consumed only by the boundary validation below.
    std::vector<bool> consumeAcknowledgements;
    std::size_t childIndex = 0;
    for (const auto &child : node.children) {
      const bool acknowledged =
          childIndex < node.argumentIntents.size() &&
          node.argumentIntents[childIndex].kind ==
              SourceCallBoundaryIntentKind::ConsumeAcknowledged;
      ++childIndex;
      auto argument = analyze(*child, std::move(result.normal), true);
      result.normal = std::move(argument.normal);
      appendAbrupt(result.abrupt, std::move(argument.abrupt));
      result.completeness =
          mergeCompleteness(result.completeness, argument.completeness);
      if (!result.normal.reachable())
        return result;
      if (!argument.value.has_value()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      arguments.push_back(*argument.value);
      types.push_back(argument.value->type.kind == SourceFlowValueTypeKind::Unit
                          ? FunctionResultValueType::unit()
                          : FunctionResultValueType::mvm(
                                *argument.value->type.mvmType));
      consumeAcknowledgements.push_back(acknowledged);
    }
    const auto *callee = resolution(node, SourceLexicalUseKind::CallCallee);
    CallableResolution resolutionResult{
        CallableResolutionStatus::UnknownCallable, std::nullopt, {}};
    if (callee != nullptr && callee->kind ==
                                 SourceLexicalResolutionKind::LexicalSymbol &&
        callee->symbol.has_value()) {
      resolutionResult =
          authority_.resolveInternal(*callee->symbol, types, node.span);
    } else {
      // N1.4 exact-sqrt construction intrinsic (producer-parallel): the
      // callee did not resolve to a user-declared function, so the ONE
      // shared predicate decides. The flow lane carries the same
      // value-dependent result class; invalid shapes fail closed with
      // the same call-argument diagnostic.
      const auto intrinsic = classifyExactSqrtCall(node);
      if (intrinsic.kind ==
          ExactSqrtCallClassification::Kind::Constructible) {
        result.value =
            Value{SourceFlowValueType::mvm(*intrinsic.resultClass.asBuiltin()),
                  std::nullopt};
        return result;
      }
      if (intrinsic.kind ==
          ExactSqrtCallClassification::Kind::InvalidArgument) {
        diagnose(SourceControlFlowDiagnosticKind::CallArgumentMismatch,
                 node.span,
                 "exact sqrt construction requires one nonnegative Int64 "
                 "literal argument");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
      // N2 Gate B output intrinsics (producer-parallel): print/println
      // with one printable argument produce Unit. The callee did not
      // resolve to a user-declared function (the shadowing law); the ONE
      // shared predicate decides printability from the argument's
      // already-computed flow type. Presentation itself is a runtime
      // concern; this lane only proves the source shape is legal.
      const auto output = classifyOutputCall(
          node, arguments.size() == 1 ? arguments.front().type.mvmType
                                      : std::nullopt);
      if (output.kind == OutputCallClassification::Kind::Printable) {
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
        return result;
      }
      if (output.kind == OutputCallClassification::Kind::InvalidArity) {
        diagnose(SourceControlFlowDiagnosticKind::CallArgumentMismatch,
                 node.span,
                 "print/println require exactly one argument");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
      if (output.kind == OutputCallClassification::Kind::NotPrintable) {
        diagnose(SourceControlFlowDiagnosticKind::CallArgumentMismatch,
                 node.span,
                 "print/println argument type is not printable in v0");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
      // Approximation Gate: approx.float32 / approx.float64 with one
      // exact-domain argument produce the floating target type. The ONE
      // shared predicate decides; a dotted callee can never resolve to a
      // user function, so no shadowing analysis is needed.
      const auto approx = classifyApproxCall(
          node, arguments.size() == 1 ? arguments.front().type.mvmType
                                      : std::nullopt);
      if (approx.kind == ApproxCallClassification::Kind::Approximable) {
        result.value =
            Value{SourceFlowValueType::mvm(approx.target), std::nullopt};
        return result;
      }
      if (approx.kind == ApproxCallClassification::Kind::InvalidArity) {
        diagnose(SourceControlFlowDiagnosticKind::CallArgumentMismatch,
                 node.span,
                 "approx.float32/approx.float64 require exactly one "
                 "argument");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
      if (approx.kind ==
          ApproxCallClassification::Kind::NotApproximable) {
        diagnose(SourceControlFlowDiagnosticKind::CallArgumentMismatch,
                 node.span,
                 "approx.* requires one exact numeric argument (Int64, "
                 "Rational, or Irrational)");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
      resolutionResult = authority_.resolveExternal(node.text, types, node.span);
    }

    if (resolutionResult.status != CallableResolutionStatus::Resolved ||
        !resolutionResult.callable.has_value()) {
      const bool unavailable =
          resolutionResult.status == CallableResolutionStatus::EffectUnavailable ||
          resolutionResult.status ==
              CallableResolutionStatus::BorrowedLocalResultInvalid ||
          resolutionResult.status ==
              CallableResolutionStatus::BorrowedResultRootUnavailable;
      diagnose(unavailable
                   ? SourceControlFlowDiagnosticKind::ExpressionEffectUnavailable
                   : SourceControlFlowDiagnosticKind::UnknownCallable,
               node.span,
               resolutionResult.message.empty()
                   ? "call has no complete canonical callable authority"
                   : resolutionResult.message);
      result.completeness = unavailable ? SourceFlowCompleteness::Unavailable
                                        : SourceFlowCompleteness::Invalid;
      return result;
    }

    std::vector<EvaluatedCallArgument> observations;
    observations.reserve(arguments.size());
    for (std::size_t i = 0; i < arguments.size(); ++i)
      // Struct v0 Closure S4: the caller layer supplies the authoritative
      // TypeSemantics (shared program type context, intrinsic fallback)
      // with each argument — the frozen S2-R1 pattern.
      // STEP236-AFRESH: the argument's semantic authority witness
      // produced by the same flow analysis.
      observations.push_back(EvaluatedCallArgument{
          types[i], arguments[i].value, arguments[i].lifetimeRoot,
          arguments[i].sourceBinding, arguments[i].ownership,
          arguments[i].ownsCleanupResponsibility, arguments[i].temporary,
          arguments[i].capabilityValidity, node.children[i]->span,
          types[i].kind == FunctionResultValueTypeKind::Mvm
              ? typeSemantics(*types[i].mvmType)
              : std::optional<TypeSemantics>{},
          std::make_shared<ArgumentAuthorityWitness>(
              arguments[i].authorityWitness),
          i < consumeAcknowledgements.size() && consumeAcknowledgements[i]});

    const bool consumesCallerOwnership = std::any_of(
        resolutionResult.callable->contract.parameters().begin(),
        resolutionResult.callable->contract.parameters().end(),
        [](const auto &parameter) {
          return parameter.boundaryOwnership ==
                 BoundaryOwnership::OwnershipTransferred;
        });
    std::vector<CallCallerBindingState> callerState;
    if (consumesCallerOwnership) {
      const auto callerBindings = result.normal.environment->bindings();
      callerState.reserve(callerBindings.size());
      for (const auto &fact : callerBindings)
        callerState.push_back(callerStateForFlowFact(fact));
    } else {
      // With no Consume parameter, the kernel can neither expire aliases nor
      // mutate unrelated bindings. Its only caller-state reads are the exact
      // authority-witness roots captured by the evaluated arguments.
      std::vector<BindingId> authorityBindings;
      for (const auto &observation : observations)
        if (observation.authorityWitness)
          appendAuthoritySourceBindings(*observation.authorityWitness,
                                        authorityBindings);
      std::sort(authorityBindings.begin(), authorityBindings.end());
      authorityBindings.erase(
          std::unique(authorityBindings.begin(), authorityBindings.end()),
          authorityBindings.end());
      callerState.reserve(authorityBindings.size());
      for (const auto binding : authorityBindings)
        if (const auto fact = result.normal.environment->find(binding))
          callerState.push_back(callerStateForFlowFact(*fact));
    }

    // DualJ PARAM-BOUNDARY-SURFACE: the unexpected-acknowledgement
    // check is a pure contract-vs-intent predicate and runs BEFORE the
    // kernel (frozen §15). No authority facts, no state change; the
    // marker is never a request to select another callable.
    if (const auto violation = checkUnexpectedTransferAcknowledgement(
            resolutionResult.callable->contract, observations)) {
      diagnose(
          SourceControlFlowDiagnosticKind::
              UnexpectedOwnershipTransferAcknowledgement,
          violation->span, violation->message);
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }

    const auto applied = applyCanonicalCallSite(
        *resolutionResult.callable, observations, callerState, node.span);
    if (!applied.application.has_value()) {
      const auto &diagnostic = *applied.diagnostic;
      SourceControlFlowDiagnosticKind kind =
          SourceControlFlowDiagnosticKind::ExpressionEffectUnavailable;
      switch (diagnostic.kind) {
      case CallSiteDiagnosticKind::InvalidCall:
        kind = SourceControlFlowDiagnosticKind::CallArgumentMismatch;
        break;
      case CallSiteDiagnosticKind::EffectUnavailable:
        break;
      case CallSiteDiagnosticKind::OwnershipTransferUnavailable:
        kind = SourceControlFlowDiagnosticKind::OwnershipTransferUnavailable;
        break;
      case CallSiteDiagnosticKind::LifetimeViolation:
        kind = SourceControlFlowDiagnosticKind::LifetimeViolation;
        break;
      case CallSiteDiagnosticKind::AliasConsumeConflict:
        kind = SourceControlFlowDiagnosticKind::AliasConsumeConflict;
        break;
      case CallSiteDiagnosticKind::UseAfterConsume:
        kind = SourceControlFlowDiagnosticKind::UseAfterConsume;
        break;
      case CallSiteDiagnosticKind::ArgumentAuthorityExpired:
        kind = SourceControlFlowDiagnosticKind::ArgumentAuthorityExpired;
        break;
      case CallSiteDiagnosticKind::ResultRelationUnavailable:
        kind = SourceControlFlowDiagnosticKind::ResultRelationUnavailable;
        break;
      }
      diagnose(kind, diagnostic.span, diagnostic.message);
      result.completeness =
          diagnostic.kind == CallSiteDiagnosticKind::EffectUnavailable
              ? SourceFlowCompleteness::Unavailable
              : SourceFlowCompleteness::Invalid;
      return result;
    }

    // DualJ PARAM-BOUNDARY-SURFACE: the missing-acknowledgement law runs
    // ONLY after the kernel's Phase A succeeded (frozen §13/§14): every
    // independent transfer-authority blocker already produced its own
    // diagnostic inside the kernel. The successful kernel result is
    // discarded on violation, so the rejection changes zero caller state.
    if (const auto violation = checkMissingTransferAcknowledgement(
            resolutionResult.callable->contract, observations)) {
      diagnose(SourceControlFlowDiagnosticKind::
                   MissingOwnershipTransferAcknowledgement,
               violation->span, violation->message);
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }

    const auto &application = *applied.application;
    if (resolutionResult.callable->contract.hasNontrivialResultContract())
      result.resultAlternatives.assign(
          resolutionResult.callable->contract.resultAlternatives().begin(),
          resolutionResult.callable->contract.resultAlternatives().end());
    for (const auto &post : application.postCallerState) {
      const auto current = result.normal.environment->find(post.binding);
      if (!current.has_value())
        continue;
      auto fact = *current;
      const bool moved = fact.core.init == InitState::Initialized &&
                         post.init == InitState::Uninitialized;
      fact.core.init = post.init;
      fact.core.identity = post.value;
      fact.lifetimeRoot = post.lifetimeRoot;
      fact.capabilityValidity = post.capabilityValidity;
      if (moved) {
        fact.absentCauses =
            cause(SourceAbsentCause::MovedFrom, node.span);
        fact.ownership =
            cleanupOwnershipForType(fact.core.type,
                                    SourceOwnershipFlowState::Borrowed);
      }
      result.normal.environment->set(std::move(fact));
    }
    for (const auto &transfer : application.ownershipTransfers)
      if (transfer.sourceBinding.has_value())
        cleanup(SourceCleanupFlowActionKind::TransferCurrent,
                SourceCleanupFlowEdgeKind::Normal, *transfer.sourceBinding,
                node.span);

    if (application.completion == CallableCompletion::AlwaysDiverges) {
      result.abrupt.push_back(
          SourceAbruptFlow{SourceAbruptFlowKind::Divergence, std::nullopt,
                           *result.normal.environment, node.span});
      result.normal = SourceNormalFlow::noNormalFlow();
      return result;
    }
    if (application.completion == CallableCompletion::MayDiverge)
      result.abrupt.push_back(
          SourceAbruptFlow{SourceAbruptFlowKind::Divergence, std::nullopt,
                           *result.normal.environment, node.span});
    if (application.result.has_value()) {
      const auto &produced = *application.result;
      const auto flow = produced.type.kind == FunctionResultValueTypeKind::Unit
                            ? SourceFlowValueType::unit()
                            : SourceFlowValueType::mvm(*produced.type.mvmType);
      const auto identity = produced.actualRoot.value_or(IdentityState::unknown());
      // STEP236-AFRESH (abstract world): Owned results are evaluation-
      // owned (fresh instantiation OR SAME-V pass-through under a new
      // current authority); Borrowed results fold the producer
      // argument's own witness transitively from the producer
      // application's relation facts.
      ArgumentAuthorityWitness resultWitness =
          ArgumentAuthorityWitness::evaluationOwned();
      if (produced.contract.ownership != ResultOwnership::Owned) {
        if (const auto parameter =
                produced.contract.relation.parameterIndex();
            parameter.has_value() &&
            parameter->value() < observations.size())
          resultWitness = ArgumentAuthorityWitness::borrowed(
              observations[parameter->value()].authorityWitness);
      }
      result.value = Value{flow, std::nullopt, identity, identity,
                           produced.contract.ownership == ResultOwnership::Owned
                               ? CallArgumentOwnership::Owned
                               : CallArgumentOwnership::Borrowed,
                           produced.contract.ownership == ResultOwnership::Owned &&
                               produced.type.kind == FunctionResultValueTypeKind::Mvm &&
                               knownToRequireCleanup(*produced.type.mvmType),
                           true, CallCapabilityValidity::Valid,
                           std::move(resultWitness)};
    }
    return result;
  }

  [[nodiscard]] Effect analyzeTry(const SourceSyntaxNode &node,
                                  SourceNormalFlow incoming) {
    auto result = analyze(*node.children.front(), std::move(incoming), true);
    if (result.resultAlternatives.empty())
      return result; // redundant try on ordinary -> A
    const semantics::FunctionResultAlternative *normal = nullptr;
    std::size_t normalCount = 0;
    for (const auto &alternative : result.resultAlternatives) {
      if (alternative.role ==
          semantics::FunctionResultAlternativeRole::Normal) {
        normal = &alternative;
        ++normalCount;
      } else if (result.normal.reachable()) {
        result.abrupt.push_back(SourceAbruptFlow{
            SourceAbruptFlowKind::StructuredPropagation, std::nullopt,
            *result.normal.environment, node.span, alternative});
      }
    }
    if (normalCount != 1 || normal == nullptr) {
      result.value.reset();
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    result.value = Value{
        normal->payloadType.kind == FunctionResultValueTypeKind::Unit
            ? SourceFlowValueType::unit()
            : SourceFlowValueType::mvm(*normal->payloadType.mvmType),
        std::nullopt};
    result.resultAlternatives.clear();
    return result;
  }

  [[nodiscard]] Effect analyzeResultHandler(const SourceSyntaxNode &node,
                                            SourceNormalFlow incoming,
                                            bool demanded) {
    auto invocation = analyze(*node.children.front(), std::move(incoming), true);
    if (invocation.normal.reachable() &&
        invocation.resultAlternatives.empty() &&
        (node.children.front()->kind == SourceSyntaxKind::Identifier ||
         node.children.front()->kind ==
             SourceSyntaxKind::MathematicalVariable)) {
      const auto *use = resolution(*node.children.front(),
                                   SourceLexicalUseKind::Identifier);
      const auto fact =
          use != nullptr && use->binding.has_value()
              ? find(*invocation.normal.environment, *use->binding)
              : std::optional<SourceBindingFlowFact>{};
      if (fact.has_value() && fact->core.declaredDomain.has_value())
        invocation.resultAlternatives = {
            FunctionResultAlternative{
                FunctionResultValueType::mvm(MvmTypeKind::Rational),
                FunctionResultAlternativeRole::Normal, 0},
            FunctionResultAlternative{
                FunctionResultValueType::mvm(MvmTypeKind::Irrational),
                FunctionResultAlternativeRole::Normal, 1}};
    }
    Effect result;
    appendAbrupt(result.abrupt, std::move(invocation.abrupt));
    result.completeness = invocation.completeness;
    if (!invocation.normal.reachable())
      return result;
    const auto branchEntry = *invocation.normal.environment;
    SourceNormalFlow joined = SourceNormalFlow::noNormalFlow();
    for (std::size_t index = 1; index < node.children.size(); ++index) {
      const auto &branch = *node.children[index];
      auto branchEnvironment = branchEntry;
      if (branch.nameSpan.has_value() &&
          branch.resultAlternatives.size() == 1) {
        const auto type =
            resolveType(branch.resultAlternatives.front().payloadType,
                        typeContext_);
        const auto *declaration = declarationAt(
            *branch.nameSpan,
            SourceLexicalDeclarationKind::ResultCaseBinder);
        if (type.has_value() && declaration != nullptr &&
            declaration->binding.has_value()) {
          branchEnvironment.set(SourceBindingFlowFact{
              DataflowBindingFact{*declaration->binding, *type,
                                  InitState::Initialized,
                                  IdentityState::unknown()},
              {}, declaration->span,
              cleanupOwnershipForType(*type,
                                      SourceOwnershipFlowState::Owned)});
        }
      }
      auto branchEffect = analyze(
          *branch.children.front(),
          SourceNormalFlow::reachable(std::move(branchEnvironment)), false);
      if (branchEffect.normal.reachable())
        branchEffect.normal.environment =
            project(*branchEffect.normal.environment, branchEntry, branch.span,
                    ProjectCallSite::ResultHandlerBranch,
                    lexicalScope(branch.span,
                                 SourceLexicalScopeKind::ResultCase));
      joined = joinSourceNormalFlowsImpl(joined, branchEffect.normal,
                                         typeContext_);
      appendAbrupt(result.abrupt, std::move(branchEffect.abrupt));
      result.completeness = mergeCompleteness(result.completeness,
                                              branchEffect.completeness);
    }
    result.normal = std::move(joined);
    if (demanded && result.normal.reachable())
      result.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return result;
  }

  [[nodiscard]] Effect analyzeAssignment(const SourceSyntaxNode &node,
                                         SourceNormalFlow incoming) {
    auto rhs = analyze(*node.children.front(), std::move(incoming), true);
    // Gate D (D3): target-domain absorption in the abstract flow model.
    // A fork-shaped RHS (alternatives set, no value) may land ONLY in a
    // persistent binding whose declared domain covers the set; the flow
    // lane stays permissive for every other context (the producer lane
    // owns the rejection).
    if (!rhs.resultAlternatives.empty() && rhs.normal.reachable()) {
      const auto *target =
          resolution(node, SourceLexicalUseKind::AssignmentTarget);
      if (target != nullptr && target->binding.has_value()) {
        auto &environment = *rhs.normal.environment;
        const auto destination = find(environment, *target->binding);
        bool covered = true;
        auto possibilities = ExactClassPossibilities::None;
        for (const auto &alternative : rhs.resultAlternatives) {
          covered = covered &&
                    alternative.role == FunctionResultAlternativeRole::Normal &&
                    alternative.payloadType.kind ==
                        FunctionResultValueTypeKind::Mvm &&
                    alternative.payloadType.mvmType.has_value() &&
                    isExactClassDomainMember(*alternative.payloadType.mvmType);
          if (alternative.payloadType.mvmType.has_value())
            possibilities = joinExactClassPossibilities(
                possibilities,
                exactClassPossibility(*alternative.payloadType.mvmType));
        }
        if (covered && destination.has_value() &&
            destination->core.declaredDomain.has_value() &&
            possibilities != ExactClassPossibilities::None) {
          // ONE domain commit shape: Initialized with an unknown identity and
          // the exact alternative-set mask. G2 records possibilities but does
          // not yet consume them for branch narrowing. Copy-only classes have
          // no ownership/cleanup transfer; static metadata never changes.
          auto changedDestination = *destination;
          changedDestination.core.init = InitState::Initialized;
          changedDestination.core.identity = IdentityState::unknown();
          changedDestination.core.exactClassPossibilities = possibilities;
          changedDestination.absentCauses = {};
          environment.set(std::move(changedDestination));
          rhs.value = Value{SourceFlowValueType::unit(), std::nullopt};
        }
      }
      return rhs;
    }
    if (!rhs.normal.reachable() || !rhs.value.has_value())
      return rhs;
    const auto *target =
        resolution(node, SourceLexicalUseKind::AssignmentTarget);
    if (target == nullptr || !target->binding.has_value() ||
        rhs.value->type.kind != SourceFlowValueTypeKind::Mvm) {
      diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
               node.span, "assignment lacks a resolved MVM transfer");
      rhs.completeness = SourceFlowCompleteness::Unavailable;
      return rhs;
    }
    auto &environment = *rhs.normal.environment;
    auto destination = find(environment, *target->binding);
    if (!destination.has_value()) {
      const auto *declaration =
          lexical_.findDeclarationForBinding(*target->binding);
      environment.set(SourceBindingFlowFact{
          DataflowBindingFact{*target->binding, *rhs.value->type.mvmType,
                              InitState::Uninitialized, IdentityState::none()},
          cause(SourceAbsentCause::NeverInitialized,
                node.nameSpan.value_or(node.span)),
          declaration == nullptr ? node.nameSpan.value_or(node.span)
                                 : declaration->span,
          cleanupOwnershipForType(*rhs.value->type.mvmType,
                                  SourceOwnershipFlowState::Owned)});
      destination = find(environment, *target->binding);
    }
    // Gate D: for a persistent exact-classification destination the
    // DECLARED DOMAIN is the compatibility authority (the binding's key
    // type is only a path-invariant representative, never its value-type
    // authority). Ordinary destinations keep the frozen fixed-type law.
    const bool domainDestination =
        destination->core.declaredDomain.has_value();
    if (domainDestination
            ? !isExactClassDomainMember(*rhs.value->type.mvmType)
            : destination->core.type != *rhs.value->type.mvmType) {
      diagnose(SourceControlFlowDiagnosticKind::AssignmentTypeMismatch,
               node.span,
               domainDestination
                   ? "assigned value's class is outside the declared "
                         "Rational ? Irrational domain"
                   : "assignment changes the fixed BindingId type",
               destination->core.binding);
      rhs.completeness = SourceFlowCompleteness::Invalid;
      return rhs;
    }
    const bool selfAssignment =
        rhs.value->sourceBinding == destination->core.binding;
    if (rhs.value->sourceBinding.has_value() && !selfAssignment &&
        hasAssignmentMode(destination->core.type, AssignmentMode::Move)) {
      const auto source = find(environment, *rhs.value->sourceBinding);
      if (!source.has_value() ||
          source->ownership != SourceOwnershipFlowState::Owned) {
        diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
                 node.span,
                 "Move requires uniform owned current-value authority",
                 rhs.value->sourceBinding);
        rhs.completeness = SourceFlowCompleteness::Unavailable;
        return rhs;
      }
    }
    if (!selfAssignment)
      cleanupOwnedCurrent(SourceCleanupFlowActionKind::RetireCurrent,
                          SourceCleanupFlowEdgeKind::Normal, *destination,
                          node.span);
    if (rhs.value->sourceBinding.has_value()) {
      if (domainDestination) {
        // Gate D Copy-only domain commit: both exact classes are
        // {Copy, no-cleanup}, so the source keeps its value untouched
        // and the destination becomes Initialized with an unknown
        // (fresh, unaliased) identity. The destination's key type and
        // declared-domain tag are metadata and never change.
        auto changedDestination = *destination;
        changedDestination.core.init = InitState::Initialized;
        changedDestination.core.identity = IdentityState::unknown();
        auto possibilities =
            exactClassPossibility(*rhs.value->type.mvmType);
        const auto source = find(environment, *rhs.value->sourceBinding);
        if (source.has_value() && source->core.declaredDomain.has_value())
          possibilities = source->core.exactClassPossibilities;
        changedDestination.core.exactClassPossibilities = possibilities;
        changedDestination.absentCauses = {};
        environment.set(std::move(changedDestination));
        rhs.value = Value{SourceFlowValueType::unit(), std::nullopt};
        return rhs;
      }
      // ONE canonical abstract transfer: authoritative TypeSemantics
      // (context-aware: builtin intrinsic + finalized nominal) routes
      // into the SAME DataflowTransfer state machine for every type
      // category. The flow never re-implements the transition; it only
      // attaches its own lattice concerns (ownership, moved-from
      // causes, cleanup actions) around the canonical core result.
      const auto sourceBinding = *rhs.value->sourceBinding;
      const auto source = find(environment, sourceBinding);
      const auto sourceSemantics = typeSemantics(destination->core.type);
      std::optional<DataflowAssignmentFactTransfer> transferred;
      if (source.has_value() && sourceSemantics.has_value()) {
        if (source->core.declaredDomain.has_value() &&
            !destination->core.declaredDomain.has_value())
          transferred = transferNarrowedExactClassReadCopy(
              source->core, destination->core,
              *rhs.value->type.mvmType);
        else
          transferred = transferDataflowAssignmentFacts(
              source->core, destination->core, *sourceSemantics);
      }
      if (!transferred.has_value()) {
        diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
                 node.span,
                 "canonical abstract Copy/Move transfer rejected state",
                 sourceBinding);
        rhs.completeness = SourceFlowCompleteness::Invalid;
        return rhs;
      }
      auto changedSource = *source;
      auto changedDestination = *destination;
      changedSource.core = transferred->source;
      changedDestination.core = transferred->destination;
      if (changedSource.core.init == InitState::Initialized)
        changedSource.absentCauses = {};
      if (changedDestination.core.init == InitState::Initialized)
        changedDestination.absentCauses = {};
      if (sourceSemantics->assignmentMode == AssignmentMode::Move &&
          sourceBinding != destination->core.binding) {
        changedDestination.ownership = changedSource.ownership;
        changedSource.absentCauses =
            cause(SourceAbsentCause::MovedFrom, node.children.front()->span);
      }
      environment.set(std::move(changedSource));
      environment.set(std::move(changedDestination));
      if (sourceSemantics->assignmentMode == AssignmentMode::Move &&
          sourceBinding != destination->core.binding)
        cleanup(SourceCleanupFlowActionKind::TransferCurrent,
                SourceCleanupFlowEdgeKind::Normal, sourceBinding, node.span,
                destination->core.binding);
    } else {
      auto changedDestination = *destination;
      changedDestination.core.init = InitState::Initialized;
      changedDestination.core.identity = IdentityState::unknown();
      if (domainDestination)
        changedDestination.core.exactClassPossibilities =
            exactClassPossibility(*rhs.value->type.mvmType);
      changedDestination.absentCauses = {};
      if (conservativelyRequiresCleanup(changedDestination.core.type))
        changedDestination.ownership = SourceOwnershipFlowState::Owned;
      environment.set(std::move(changedDestination));
    }
    rhs.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return rhs;
  }

  [[nodiscard]] Effect analyzeDeclaration(const SourceSyntaxNode &node,
                                          SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    if (!node.resultType.has_value()) {
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    const auto type = resolveType(*node.resultType, typeContext_);
    if (!type.has_value()) {
      result.completeness = SourceFlowCompleteness::Unavailable;
      return result;
    }
    // TYPE-FIRST 0.0.1 multi-declarator: ONE shared TypeExpr; every
    // declarator installs its own flow fact in source order. An
    // initializer is analyzed BEFORE its declarator's fact exists, so
    // earlier declarators are visible to later initializers and the
    // declarator's own name resolves outward (frozen single-declaration
    // self-reference law). The canonical DataflowTransfer state machine
    // remains the sole transfer authority.
    for (const auto &declarator : node.declarators) {
      const auto *declaration =
          declarationAt(declarator.nameSpan,
                        SourceLexicalDeclarationKind::ExplicitVariable);
      if (declaration == nullptr || !declaration->binding.has_value()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      std::optional<Value> initializer;
      if (declarator.initializer) {
        auto init =
            analyze(*declarator.initializer, std::move(result.normal), true);
        result.normal = std::move(init.normal);
        initializer = init.value;
        appendAbrupt(result.abrupt, std::move(init.abrupt));
        result.completeness =
            mergeCompleteness(result.completeness, init.completeness);
        if (!result.normal.reachable())
          return result;
      }
      SourceBindingFlowFact fact{
          DataflowBindingFact{*declaration->binding, *type,
                              InitState::Uninitialized, IdentityState::none()},
          cause(SourceAbsentCause::NeverInitialized, declaration->span),
          declaration->span,
          cleanupOwnershipForType(*type, SourceOwnershipFlowState::Owned)};
      result.normal.environment->set(fact);
      if (initializer.has_value()) {
        if (initializer->type != SourceFlowValueType::mvm(*type)) {
          diagnose(SourceControlFlowDiagnosticKind::AssignmentTypeMismatch,
                   declarator.nameSpan, "initializer has the wrong exact type",
                   *declaration->binding);
          result.completeness = SourceFlowCompleteness::Invalid;
        } else if (initializer->sourceBinding.has_value()) {
          const auto initializerSemantics = typeSemantics(*type);

          if (initializerSemantics.has_value() &&
              initializerSemantics->assignmentMode == AssignmentMode::Move) {
            const auto source =
                find(*result.normal.environment, *initializer->sourceBinding);

            if (source.has_value() &&
                source->ownership != SourceOwnershipFlowState::Owned) {
              diagnose(
                  SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
                  declarator.nameSpan,
                  "Move initializer requires uniform owned authority",
                  source->core.binding);
              result.completeness = SourceFlowCompleteness::Unavailable;
              return result;
            }
          }

          const auto source =
              find(*result.normal.environment, *initializer->sourceBinding);
          const auto destination =
              find(*result.normal.environment, *declaration->binding);
          std::optional<DataflowAssignmentFactTransfer> transferred;
          if (source.has_value() && destination.has_value() &&
              initializerSemantics.has_value()) {
            if (source->core.declaredDomain.has_value() &&
                !destination->core.declaredDomain.has_value())
              transferred = transferNarrowedExactClassReadCopy(
                  source->core, destination->core, *type);
            else
              transferred = transferDataflowAssignmentFacts(
                  source->core, destination->core, *initializerSemantics);
          }

          if (!transferred.has_value()) {
            diagnose(
                SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
                declarator.nameSpan,
                "canonical initializer transfer rejected state");
            result.completeness = SourceFlowCompleteness::Invalid;
          } else {
            auto changedSource = *source;
            auto changedDestination = *destination;
            changedSource.core = transferred->source;
            changedDestination.core = transferred->destination;
            if (changedSource.core.init == InitState::Initialized)
              changedSource.absentCauses = {};
            if (changedDestination.core.init == InitState::Initialized)
              changedDestination.absentCauses = {};
            if (initializerSemantics->assignmentMode == AssignmentMode::Move) {
              changedDestination.ownership = changedSource.ownership;
              changedSource.absentCauses = cause(
                  SourceAbsentCause::MovedFrom, declarator.initializer->span);
            }
            result.normal.environment->set(std::move(changedSource));
            result.normal.environment->set(std::move(changedDestination));

            if (initializerSemantics->assignmentMode == AssignmentMode::Move) {
              cleanup(SourceCleanupFlowActionKind::TransferCurrent,
                      SourceCleanupFlowEdgeKind::Normal,
                      *initializer->sourceBinding, declarator.nameSpan,
                      *declaration->binding);
            }
          }
        } else {
          auto installed =
              *find(*result.normal.environment, *declaration->binding);
          installed.core.init = InitState::Initialized;
          installed.core.identity = IdentityState::unknown();
          installed.absentCauses = {};
          if (conservativelyRequiresCleanup(installed.core.type))
            installed.ownership = SourceOwnershipFlowState::Owned;
          result.normal.environment->set(std::move(installed));
        }
      }
    }
    result.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return result;
  }

  // Gate D: persistent exact-classification declaration in the abstract
  // flow model. The declared domain {Rational, Irrational} is validated
  // against the resolved types; every declarator installs an
  // Uninitialized flow fact carrying the declared-domain metadata tag
  // (U = Empty slot; there is NO value to track). Initialization of
  // such a binding is diagnosed by the producer lane (the rejecting
  // authority); here it only marks the flow incomplete.
  [[nodiscard]] Effect analyzeExactClassDeclaration(const SourceSyntaxNode &node,
                                                    SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    if (!node.resultType.has_value() || !node.domainType.has_value()) {
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    const auto first = resolveType(*node.resultType, typeContext_);
    const auto second = resolveType(*node.domainType, typeContext_);
    if (!first.has_value() || !second.has_value() ||
        !isExactClassDomainMember(*first) ||
        !isExactClassDomainMember(*second) || *first == *second) {
      result.completeness = SourceFlowCompleteness::Unavailable;
      return result;
    }
    for (const auto &declarator : node.declarators) {
      const auto *declaration =
          declarationAt(declarator.nameSpan,
                        SourceLexicalDeclarationKind::ExplicitVariable);
      if (declaration == nullptr || !declaration->binding.has_value()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      if (declarator.initializer) {
        auto init =
            analyze(*declarator.initializer, std::move(result.normal), true);
        result.normal = std::move(init.normal);
        appendAbrupt(result.abrupt, std::move(init.abrupt));
        result.completeness =
            mergeCompleteness(result.completeness, init.completeness);
        if (!result.normal.reachable())
          return result;
        // Gate D: the declared domain is the compatibility authority.
        // Both exact classes are {Copy, no-cleanup}, so initialization
        // is the ONE domain commit: Initialized, unknown (fresh,
        // unaliased) identity, metadata untouched. An unresolved fork
        // initializer (alternatives set, no value) is absorbed the same
        // way when the domain covers the set (D3).
        auto possibilities = ExactClassPossibilities::None;
        bool member =
            init.value.has_value() &&
            init.value->type.kind == SourceFlowValueTypeKind::Mvm &&
            init.value->type.mvmType.has_value() &&
            isExactClassDomainMember(*init.value->type.mvmType);
        if (member) {
          possibilities =
              exactClassPossibility(*init.value->type.mvmType);
          if (init.value->sourceBinding.has_value()) {
            const auto source = find(*result.normal.environment,
                                     *init.value->sourceBinding);
            if (source.has_value() &&
                source->core.declaredDomain.has_value())
              possibilities = source->core.exactClassPossibilities;
          }
        }
        if (!init.value.has_value() && !init.resultAlternatives.empty()) {
          member = true;
          for (const auto &alternative : init.resultAlternatives) {
            member = member &&
                     alternative.role == FunctionResultAlternativeRole::Normal &&
                     alternative.payloadType.kind ==
                         FunctionResultValueTypeKind::Mvm &&
                     alternative.payloadType.mvmType.has_value() &&
                     isExactClassDomainMember(*alternative.payloadType.mvmType);
            if (alternative.payloadType.mvmType.has_value())
              possibilities = joinExactClassPossibilities(
                  possibilities,
                  exactClassPossibility(*alternative.payloadType.mvmType));
          }
        }
        if (!member || possibilities == ExactClassPossibilities::None) {
          diagnose(SourceControlFlowDiagnosticKind::AssignmentTypeMismatch,
                   declarator.nameSpan,
                   "initializer's class is outside the declared "
                   "Rational ? Irrational domain",
                   *declaration->binding);
          result.completeness = SourceFlowCompleteness::Invalid;
          return result;
        }
        SourceBindingFlowFact installedFact{
            DataflowBindingFact{*declaration->binding,
                                MvmTypeKind::Rational,
                                InitState::Initialized,
                                IdentityState::unknown(),
                                DeclaredExactClassDomain{}, possibilities},
            {}, declaration->span,
            cleanupOwnershipForType(MvmTypeKind::Rational,
                                    SourceOwnershipFlowState::Owned)};
        result.normal.environment->set(installedFact);
        continue;
      }
      SourceBindingFlowFact fact{
          DataflowBindingFact{*declaration->binding,
                              MvmTypeKind::Rational,
                              InitState::Uninitialized, IdentityState::none(),
                              DeclaredExactClassDomain{},
                              ExactClassPossibilities::None},
          cause(SourceAbsentCause::NeverInitialized, declaration->span),
          declaration->span,
          cleanupOwnershipForType(MvmTypeKind::Rational,
                                  SourceOwnershipFlowState::Owned)};
      result.normal.environment->set(fact);
    }
    result.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return result;
  }

  // TYPE-FIRST 0.0.1 `x op= rhs` in the abstract flow model: the target
  // must be a visible, initialized, assignable binding; the operand must
  // match the binding's fixed type; the frozen arithmetic domain is
  // Int64/Float64 only (String/Bool/Vector/nominal stay Invalid). The
  // write-back keeps the destination Initialized with unknown identity —
  // a fresh computed value, never aliasing the operand source.
  [[nodiscard]] Effect analyzeCompoundAssignment(const SourceSyntaxNode &node,
                                                 SourceNormalFlow incoming) {
    auto rhs = analyze(*node.children.front(), std::move(incoming), true);
    if (!rhs.normal.reachable() || !rhs.value.has_value())
      return rhs;
    const auto *target =
        resolution(node, SourceLexicalUseKind::AssignmentTarget);
    if (target == nullptr || !target->binding.has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
               node.span,
               "compound assignment lacks a resolved binding target");
      rhs.completeness = SourceFlowCompleteness::Unavailable;
      return rhs;
    }
    auto &environment = *rhs.normal.environment;
    const auto destination = find(environment, *target->binding);
    if (!destination.has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::MissingVisibleBinding,
               node.span,
               "compound assignment target has no visible flow fact",
               *target->binding);
      rhs.completeness = SourceFlowCompleteness::Incomplete;
      return rhs;
    }
    if (destination->core.init != InitState::Initialized) {
      diagnose(SourceControlFlowDiagnosticKind::UseOfUninitializedBinding,
               node.nameSpan.value_or(node.span),
               "compound assignment target is not initialized",
               destination->core.binding);
      rhs.completeness = SourceFlowCompleteness::Invalid;
      return rhs;
    }
    if (rhs.value->type != SourceFlowValueType::mvm(destination->core.type)) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               "compound assignment operand type does not match the binding's "
               "fixed type");
      rhs.completeness = SourceFlowCompleteness::Invalid;
      return rhs;
    }
    if (destination->core.type != MvmTypeKind::Int64 &&
        destination->core.type != MvmTypeKind::Float64) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               "compound assignment has no authorized arithmetic for this "
               "binding type");
      rhs.completeness = SourceFlowCompleteness::Invalid;
      return rhs;
    }
    auto changedDestination = *destination;
    changedDestination.core.init = InitState::Initialized;
    changedDestination.core.identity = IdentityState::unknown();
    changedDestination.absentCauses = {};
    environment.set(std::move(changedDestination));
    rhs.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return rhs;
  }

  // TYPE-FIRST 0.0.1 `i++` / `i--` in the abstract flow model.
  // Increment type domain audit: Int64 ONLY — the unit increment is the
  // frozen Int64 + Int64 authority on the constant 1; Float64 has no
  // exact-type unit-increment authority without inventing conversion.
  [[nodiscard]] Effect analyzeIncrementStatement(const SourceSyntaxNode &node,
                                                 SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    const auto *target =
        resolution(node, SourceLexicalUseKind::AssignmentTarget);
    if (target == nullptr || !target->binding.has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
               node.span,
               "postfix increment lacks a resolved binding target");
      result.completeness = SourceFlowCompleteness::Unavailable;
      return result;
    }
    const auto destination =
        find(*result.normal.environment, *target->binding);
    if (!destination.has_value()) {
      diagnose(SourceControlFlowDiagnosticKind::MissingVisibleBinding,
               node.span,
               "postfix increment target has no visible flow fact",
               *target->binding);
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    if (destination->core.init != InitState::Initialized) {
      diagnose(SourceControlFlowDiagnosticKind::UseOfUninitializedBinding,
               node.nameSpan.value_or(node.span),
               "postfix increment target is not initialized",
               destination->core.binding);
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    if (destination->core.type != MvmTypeKind::Int64) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType,
               node.nameSpan.value_or(node.span),
               "postfix increment/decrement requires an Int64 binding");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    auto changedDestination = *destination;
    changedDestination.core.init = InitState::Initialized;
    changedDestination.core.identity = IdentityState::unknown();
    changedDestination.absentCauses = {};
    result.normal.environment->set(std::move(changedDestination));
    result.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return result;
  }

  [[nodiscard]] Effect analyzeIf(const SourceSyntaxNode &node,
                                 SourceNormalFlow incoming, bool demanded) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::flowBranchCalls;
    tool::PerfDetail::Timer branchTimer(tool::PerfDetail::flowBranchNs);
    auto condition = analyze(*node.children[0], std::move(incoming), true);
    Effect result;
    appendAbrupt(result.abrupt, std::move(condition.abrupt));
    result.completeness = condition.completeness;
    if (!condition.normal.reachable() || !condition.value.has_value() ||
        condition.value->type != SourceFlowValueType::mvm(MvmTypeKind::Bool)) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType,
               node.children[0]->span,
               "if condition must normally produce Bool");
      result.completeness = mergeCompleteness(result.completeness,
                                              SourceFlowCompleteness::Invalid);
      return result;
    }
    const auto branchEntry = *condition.normal.environment;
    auto trueEntry = SourceNormalFlow::reachable(branchEntry);
    auto falseEntry = SourceNormalFlow::reachable(branchEntry);
    refineDirectTypePredicateEdges(*node.children[0], branchEntry, trueEntry,
                                   falseEntry);
    Effect thenEffect;
    if (trueEntry.reachable())
      thenEffect =
          analyze(*node.children[1], std::move(trueEntry), demanded);
    if (thenEffect.normal.reachable())
      thenEffect.normal.environment =
          project(*thenEffect.normal.environment, branchEntry, node.span,
                  ProjectCallSite::IfThen,
                  lexicalScope(node.children[1]->span,
                               SourceLexicalScopeKind::IfThen));
    SourceNormalFlow elseNormal = std::move(falseEntry);
    std::optional<Value> elseValue;
    std::vector<SourceAbruptFlow> elseAbrupt;
    SourceFlowCompleteness elseCompleteness = SourceFlowCompleteness::Complete;
    if (node.children.size() == 3) {
      Effect elseEffect;
      if (elseNormal.reachable())
        elseEffect = analyze(*node.children[2], std::move(elseNormal), demanded);
      if (elseEffect.normal.reachable())
        elseEffect.normal.environment =
            project(*elseEffect.normal.environment, branchEntry, node.span,
                    ProjectCallSite::IfElse,
                    lexicalScope(node.children[2]->span,
                                 SourceLexicalScopeKind::IfElse));
      elseNormal = std::move(elseEffect.normal);
      elseValue = std::move(elseEffect.value);
      elseAbrupt = std::move(elseEffect.abrupt);
      elseCompleteness = elseEffect.completeness;
    } else if (demanded) {
      elseValue = Value{SourceFlowValueType::unit(), std::nullopt};
    }
    result.normal =
        joinSourceNormalFlowsImpl(thenEffect.normal, elseNormal,
                                  typeContext_);
    appendAbrupt(result.abrupt, std::move(thenEffect.abrupt));
    appendAbrupt(result.abrupt, std::move(elseAbrupt));
    result.completeness = mergeCompleteness(
        result.completeness,
        mergeCompleteness(thenEffect.completeness, elseCompleteness));
    if (demanded) {
      if (thenEffect.value.has_value() && elseValue.has_value() &&
          thenEffect.value->type == elseValue->type)
        result.value = Value{thenEffect.value->type, std::nullopt};
      else if (result.normal.reachable())
        result.completeness = SourceFlowCompleteness::Invalid;
    }
    return result;
  }

  void refineDirectTypePredicateEdges(const SourceSyntaxNode &condition,
                                      const SourceFlowEnvironment &incoming,
                                      SourceNormalFlow &whenTrue,
                                      SourceNormalFlow &whenFalse) {
    // Gate G v0 deliberately recognizes only the predicate AST itself. A Bool
    // variable carrying its result has no relational provenance.
    if (condition.kind != SourceSyntaxKind::TypePredicate ||
        condition.children.size() != 1 || !condition.typePattern.has_value())
      return;
    const auto &root = *condition.children.front();
    const auto *use = resolution(root, SourceLexicalUseKind::Identifier);
    const auto pattern = resolveTypeObservationPattern(*condition.typePattern);
    if (use == nullptr || !use->binding.has_value() || !pattern.has_value())
      return;
    const auto fact = find(incoming, *use->binding);
    if (!fact.has_value() || !fact->core.declaredDomain.has_value())
      return;
    const auto refinement = refineClassificationTypestate(
        ClassificationTypestate{fact->core.init,
                                fact->core.exactClassPossibilities},
        *fact->core.declaredDomain, *pattern);
    const auto materializeEdge = [&](
                                     std::optional<ClassificationTypestate>
                                         state) -> SourceNormalFlow {
      if (!state.has_value())
        return SourceNormalFlow::noNormalFlow();
      auto environment = incoming;
      auto refined = *fact;
      refined.core.init = state->init;
      refined.core.exactClassPossibilities = state->active;
      if (state->init == InitState::Uninitialized) {
        refined.core.identity = IdentityState::none();
      } else if (state->init == InitState::Initialized) {
        refined.absentCauses = {};
      }
      environment.set(std::move(refined));
      return SourceNormalFlow::reachable(std::move(environment));
    };
    whenTrue = materializeEdge(refinement.whenTrue);
    whenFalse = materializeEdge(refinement.whenFalse);
  }

  [[nodiscard]] Effect analyzeReturn(const SourceSyntaxNode &node,
                                     SourceNormalFlow incoming) {
    Effect operand;
    if (node.children.empty()) {
      operand.normal = std::move(incoming);
      operand.value = Value{SourceFlowValueType::unit(), std::nullopt};
    } else {
      operand = analyze(*node.children.front(), std::move(incoming), true);
    }
    if (operand.normal.reachable() && operand.value.has_value()) {
      if (operand.value->sourceBinding.has_value() &&
          operand.value->type.kind == SourceFlowValueTypeKind::Mvm &&
          hasAssignmentMode(*operand.value->type.mvmType,
                            AssignmentMode::Move)) {
        const auto source =
            find(*operand.normal.environment, *operand.value->sourceBinding);
        if (source->ownership == SourceOwnershipFlowState::Owned) {
          cleanup(SourceCleanupFlowActionKind::StageCurrentResult,
                  SourceCleanupFlowEdgeKind::Return,
                  *operand.value->sourceBinding, node.span);
          auto movedSource = *source;
          movedSource.core.init = InitState::Uninitialized;
          movedSource.core.identity = IdentityState::none();
          movedSource.absentCauses =
              cause(SourceAbsentCause::MovedFrom, node.span);
          operand.normal.environment->set(std::move(movedSource));
        } else if (source->ownership == SourceOwnershipFlowState::MaybeOwned) {
          diagnose(
              SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
              node.span,
              "path-dependent borrowed/owned return transfer is unavailable",
              source->core.binding);
          operand.completeness = SourceFlowCompleteness::Unavailable;
        }
      }
      for (const auto &binding : operand.normal.environment->bindings()) {
        cleanupOwnedCurrent(SourceCleanupFlowActionKind::DischargeCurrent,
                            SourceCleanupFlowEdgeKind::Return, binding,
                            node.span);
      }
      operand.abrupt.push_back(
          SourceAbruptFlow{SourceAbruptFlowKind::Return, std::nullopt,
                           *operand.normal.environment, node.span});
    }
    operand.normal = SourceNormalFlow::noNormalFlow();
    operand.value.reset();
    return operand;
  }

  [[nodiscard]] Effect analyzeDiscard(const SourceSyntaxNode &node,
                                      SourceNormalFlow incoming,
                                      bool demanded) {
    const auto domain = *incoming.environment;
    auto operand = analyze(*node.children.front(), std::move(incoming), true);
    if (node.blockForm && operand.normal.reachable())
      operand.normal.environment =
          project(*operand.normal.environment, domain, node.span,
                  ProjectCallSite::DiscardBlock,
                  lexicalScope(node.children.front()->span,
                               SourceLexicalScopeKind::DiscardBlock));
    operand.value = demanded && operand.normal.reachable()
                        ? std::optional<Value>{Value{
                              SourceFlowValueType::unit(), std::nullopt}}
                        : std::nullopt;
    return operand;
  }

  [[nodiscard]] Effect analyzeLoopTransfer(const SourceSyntaxNode &node,
                                           SourceNormalFlow incoming) {
    Effect result;
    if (loopStack_.empty()) {
      diagnose(node.kind == SourceSyntaxKind::Break
                   ? SourceControlFlowDiagnosticKind::BreakOutsideLoop
                   : SourceControlFlowDiagnosticKind::ContinueOutsideLoop,
               node.span, "loop transfer has no enclosing target");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    result.abrupt.push_back(SourceAbruptFlow{
        node.kind == SourceSyntaxKind::Break ? SourceAbruptFlowKind::Break
                                             : SourceAbruptFlowKind::Continue,
        loopStack_.back(), *incoming.environment, node.span});
    result.normal = SourceNormalFlow::noNormalFlow();
    return result;
  }

  [[nodiscard]] std::optional<SourceFlowEnvironment>
  backedge(const Effect &body, SourceLoopTargetId target,
           const SourceFlowEnvironment &domain, SourceSpan span,
           std::optional<LexicalScopeId> loopBodyScope) {
    SourceNormalFlow back = body.normal;
    if (back.reachable())
      back.environment = project(*back.environment, domain, span,
                                 ProjectCallSite::LoopFallthroughBackedge,
                                 loopBodyScope,
                                 SourceCleanupFlowEdgeKind::LoopBackedge);
    for (const auto &abrupt : body.abrupt) {
      if (abrupt.kind != SourceAbruptFlowKind::Continue ||
          abrupt.loopTarget != target)
        continue;
      back = joinSourceNormalFlowsImpl(
          back, SourceNormalFlow::reachable(
                    project(abrupt.environment, domain, abrupt.span,
                            ProjectCallSite::LoopContinueBackedge,
                            loopBodyScope,
                            SourceCleanupFlowEdgeKind::LoopBackedge)),
          typeContext_);
    }
    return back.environment;
  }

  [[nodiscard]] Effect analyzeLoopBody(const SourceSyntaxNode &node,
                                       const SourceFlowEnvironment &head,
                                       SourceLoopTargetId target,
                                       std::optional<SemanticType> binderType) {
    SourceFlowEnvironment bodyEntry = head;
    if (node.kind == SourceSyntaxKind::For) {
      const auto *binder =
          declarationAt(node.nameSpan.value_or(node.span),
                        SourceLexicalDeclarationKind::LoopBinder);
      if (binder == nullptr || !binder->binding.has_value() ||
          !binderType.has_value())
        return unavailable(SourceNormalFlow::reachable(bodyEntry));
      bodyEntry.set(SourceBindingFlowFact{
          DataflowBindingFact{*binder->binding, *binderType,
                              InitState::Initialized, IdentityState::unknown()},
          {},
          binder->span,
          cleanupOwnershipForType(*binderType,
                                  SourceOwnershipFlowState::Owned)});
    }
    loopStack_.push_back(target);
    auto body =
        analyze(*node.children[1],
                SourceNormalFlow::reachable(std::move(bodyEntry)), false);
    loopStack_.pop_back();
    return body;
  }

  [[nodiscard]] Effect analyzeLoop(const SourceSyntaxNode &node,
                                   SourceNormalFlow incoming) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::flowLoopAnalysisCalls;
    const auto target = loopTarget(node.span);
    const auto loopBodyScope = lexicalScope(
        node.children[1]->span,
        node.kind == SourceSyntaxKind::For
            ? SourceLexicalScopeKind::ForBody
            : SourceLexicalScopeKind::WhileBody);
    Effect result;
    std::optional<SemanticType> binderType;
    SourceFlowEnvironment entry;
    SourceFlowEnvironment exitDomain;
    if (node.kind == SourceSyntaxKind::For) {
      auto iterable = analyze(*node.children[0], std::move(incoming), true);
      appendAbrupt(result.abrupt, std::move(iterable.abrupt));
      result.completeness = iterable.completeness;
      if (!iterable.normal.reachable() || !iterable.value.has_value())
        return result;
      const auto iteration = authority_.resolveIteration(
          iterable.value->type, node.children[0]->span);
      if (iteration.kind !=
              SourceFlowIterationResolutionKind::KnownFreshOwnedElement ||
          !iteration.elementType.has_value()) {
        diagnose(SourceControlFlowDiagnosticKind::IterableEffectUnavailable,
                 node.children[0]->span,
                 "iterable execution/effects are not completely authorized");
        result.completeness =
            iteration.kind == SourceFlowIterationResolutionKind::Invalid
                ? SourceFlowCompleteness::Invalid
                : SourceFlowCompleteness::Unavailable;
        result.normal = std::move(iterable.normal);
        return result;
      }
      binderType = iteration.elementType;
      entry = *iterable.normal.environment;
    } else {
      // The pre-loop environment is the scope anchor every loop EXIT
      // projects onto: header bindings of the two-clause form die at
      // loop exit (normal loop-scope lifetime), while outer bindings
      // keep their final loop state.
      exitDomain = *incoming.environment;
      if (node.whileInitializer) {
        // One-time initializer: analyzed ONCE here, entirely outside
        // the fixed point. The back-edge never revisits it, so
        // `continue` reaches the condition only.
        auto initializer =
            analyze(*node.whileInitializer, std::move(incoming), false);
        appendAbrupt(result.abrupt, std::move(initializer.abrupt));
        result.completeness = initializer.completeness;
        if (!initializer.normal.reachable())
          return result;
        entry = *initializer.normal.environment;
      } else {
        entry = *incoming.environment;
      }
    }

    SourceFlowEnvironment head = entry;
    const std::size_t budget = head.size() * 5 + 1;
    std::size_t iterations = 0;
    bool converged = false;
    for (std::size_t iteration = 1; iteration <= budget; ++iteration) {
      const bool previousRecord = record_;
      record_ = false;
      Effect condition;
      {
        tool::PerfDetail::Timer iterationEvalTimer(
            tool::PerfDetail::flowIterationEvalNs);
        tool::PerfDetail::Timer conditionTimer(
            tool::PerfDetail::flowProbeConditionNs);
        if (node.kind == SourceSyntaxKind::While)
          condition =
              analyze(*node.children[0], SourceNormalFlow::reachable(head), true);
        else
          condition.normal = SourceNormalFlow::reachable(head);
      }
      auto bodyEntry = condition.normal;
      if (node.kind == SourceSyntaxKind::While &&
          condition.normal.reachable()) {
        auto falseEntry = condition.normal;
        refineDirectTypePredicateEdges(*node.children[0],
                                       *condition.normal.environment,
                                       bodyEntry, falseEntry);
      }
      Effect body;
      {
        tool::PerfDetail::Timer iterationEvalTimer(
            tool::PerfDetail::flowIterationEvalNs);
        tool::PerfDetail::Timer bodyTimer(tool::PerfDetail::flowProbeBodyNs);
        if (bodyEntry.reachable() &&
            (node.kind == SourceSyntaxKind::For ||
             (condition.value.has_value() &&
              condition.value->type ==
                  SourceFlowValueType::mvm(MvmTypeKind::Bool))))
          body = analyzeLoopBody(node, *bodyEntry.environment, target, binderType);
      }
      const auto back = [&] {
        tool::PerfDetail::Timer backedgeTimer(tool::PerfDetail::flowBackedgeNs);
        return backedge(body, target, entry, node.span, loopBodyScope);
      }();
      record_ = previousRecord;
      SourceFlowEnvironment next = entry;
      if (back.has_value()) {
        const auto joined =
            joinSourceFlowEnvironmentsImpl(entry, *back, typeContext_);
        if (!joined.has_value())
          break;
        next = *joined;
      }
      ++iterations;
      if (tool::PerfDetail::enabled())
        ++tool::PerfDetail::flowLoopIterations;
      const bool sameEnvironment = [&] {
        tool::PerfDetail::Timer sameEnvTimer(tool::PerfDetail::flowSameEnvNs);
        return sameSourceEnvironment(head, next);
      }();
      if (sameEnvironment) {
        head = std::move(next);
        converged = true;
        break;
      }
      bool progressFailed;
      {
        tool::PerfDetail::Timer classifyTimer(tool::PerfDetail::flowClassifyNs);
        const auto change = classifyDataflowEnvironmentChange(
            coreEnvironment(head), coreEnvironment(next));
        progressFailed =
            !change.has_value() || !sourceEnvironmentSubsumes(next, head);
      }
      if (progressFailed)
        break;
      head = std::move(next);
    }
    if (!converged) {
      diagnose(SourceControlFlowDiagnosticKind::FixedPointInvariantFailure,
               node.span,
               "finite source loop state did not converge monotonically");
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    if (record_)
      result_.loops.push_back(SourceLoopFixedPointRecord{
          target, node.span, head, iterations, budget});

    {
      tool::PerfDetail::Timer stablePassTimer(tool::PerfDetail::flowStablePassNs);
      struct StablePassMarker {
        std::size_t &depth;
        bool active;
        StablePassMarker(std::size_t &value, bool enabled)
            : depth(value), active(enabled) {
          if (active)
            ++depth;
        }
        ~StablePassMarker() {
          if (active)
            --depth;
        }
      } stablePassMarker{stablePassDepth_, projectIdentityCensus_ != nullptr};
      Effect condition;
      if (node.kind == SourceSyntaxKind::While) {
        {
          tool::PerfDetail::Timer conditionTimer(
              tool::PerfDetail::flowStableConditionNs);
          condition = analyze(*node.children[0],
                              SourceNormalFlow::reachable(head), true);
        }
        appendAbrupt(result.abrupt, std::move(condition.abrupt));
        result.completeness =
            mergeCompleteness(result.completeness, condition.completeness);
        if (!condition.normal.reachable() || !condition.value.has_value() ||
            condition.value->type !=
                SourceFlowValueType::mvm(MvmTypeKind::Bool)) {
          diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType,
                   node.children[0]->span,
                   "while condition must normally produce Bool");
          result.completeness = SourceFlowCompleteness::Invalid;
          return result;
        }
      } else {
        condition.normal = SourceNormalFlow::reachable(head);
      }
      auto bodyEntry = condition.normal;
      auto conditionFalseExit = condition.normal;
      if (node.kind == SourceSyntaxKind::While)
        refineDirectTypePredicateEdges(*node.children[0],
                                       *condition.normal.environment, bodyEntry,
                                       conditionFalseExit);
      Effect body;
      {
        tool::PerfDetail::Timer bodyTimer(tool::PerfDetail::flowStableBodyNs);
        if (bodyEntry.reachable())
          body = analyzeLoopBody(node, *bodyEntry.environment, target,
                                 binderType);
      }
      result.completeness =
          mergeCompleteness(result.completeness, body.completeness);
      // Materialize the stable pass's backedge cleanup routes. Fixed-point
      // probes suppress externally visible actions, so they cannot substitute
      // for this path-correct edge summary.
      {
        tool::PerfDetail::Timer stableBackedgeTimer(
            tool::PerfDetail::flowStableBackedgeNs);
        (void)backedge(body, target, entry, node.span, loopBodyScope);
      }
      // While terminates from the false successor after condition transfer;
      // for terminates from iterator exhaustion at the stable head.
      if (node.kind == SourceSyntaxKind::While) {
        if (node.whileInitializer && conditionFalseExit.reachable()) {
          // Two-clause form: the false-exit environment drops the header
          // scope's bindings (normal loop-scope lifetime) while outer
          // bindings keep their final loop state. The ordinary form is
          // untouched (head already carries only enclosing bindings).
          result.normal = SourceNormalFlow::reachable(project(
              *conditionFalseExit.environment, exitDomain, node.span,
              ProjectCallSite::WhileFalseExit,
              lexicalScope(node.span, SourceLexicalScopeKind::WhileHeader),
              SourceCleanupFlowEdgeKind::Normal));
        } else {
          result.normal = std::move(conditionFalseExit);
        }
      } else {
        result.normal = SourceNormalFlow::reachable(head);
      }
      // Break exits project onto the same anchor: the pre-loop scope for
      // the two-clause form (header bindings die at ANY loop exit), the
      // loop entry environment otherwise (frozen behavior unchanged).
      const SourceFlowEnvironment &breakDomain =
          node.whileInitializer ? exitDomain : entry;
      for (auto &abrupt : body.abrupt) {
        if (abrupt.loopTarget == target &&
            abrupt.kind == SourceAbruptFlowKind::Break) {
          result.normal = joinSourceNormalFlowsImpl(
              result.normal, SourceNormalFlow::reachable(
                                 project(abrupt.environment, breakDomain,
                                         abrupt.span,
                                         ProjectCallSite::LoopBreakExit,
                                         loopBodyScope,
                                         SourceCleanupFlowEdgeKind::Break)),
              typeContext_);
          continue;
        }
        if (abrupt.loopTarget == target &&
            abrupt.kind == SourceAbruptFlowKind::Continue)
          continue;
        result.abrupt.push_back(std::move(abrupt));
      }
    } // flowStablePassNs scope
    return result;
  }

  const SourceLexicalResolutionResult &lexical_;
  const SourceControlFlowAuthority &authority_;
  const SourceSyntaxNode &function_;
  const SourceLexicalCallableRecord &callable_;
  const semantics::CanonicalCallableContract *declared_ = nullptr;
  const SourceNominalConstructionResolution *constructions_ = nullptr;
  const SourceProgramTypeContext *typeContext_ = nullptr;
  SourceAuthorityObservationRecorder *observationRecorder_ = nullptr;
  std::shared_ptr<FlowStateArena> arena_;
  SourceControlFlowFunctionResult result_;
  std::vector<std::pair<SourceSpan, SourceLoopTargetId>> loopTargets_;
  std::vector<SourceLoopTargetId> loopStack_;
  std::unique_ptr<ProjectIdentityCensus> projectIdentityCensus_;
  std::size_t stablePassDepth_ = 0;
  bool record_ = true;
};

} // namespace

const SourceFlowPoint *
SourceControlFlowFunctionResult::findFlowPoint(SourceSpan span,
                                               SourceSyntaxKind kind) const {
  // A deliberately fabricated/partially built result remains correct even
  // before finalization; production analysis finalizes before publication.
  if (flowPointLookupOrder_.size() != flowPoints.size()) {
    for (auto position = flowPoints.rbegin(); position != flowPoints.rend();
         ++position) {
      if (position->span == span && position->syntaxKind == kind)
        return &*position;
    }
    return nullptr;
  }

  const auto found = std::upper_bound(
      flowPointLookupOrder_.begin(), flowPointLookupOrder_.end(),
      std::pair{span, kind}, [this](const auto &requested, std::size_t index) {
        return flowPointLookupKeyLess(requested.first, requested.second,
                                      flowPoints[index]);
      });
  if (found == flowPointLookupOrder_.begin())
    return nullptr;
  const auto &point = flowPoints[*std::prev(found)];
  if (point.span != span || point.syntaxKind != kind)
    return nullptr;
  return &point;
}

const SourceControlFlowFunctionResult *
SourceControlFlowAnalysisResult::findFunction(
    LexicalCallableId callable) const {
  for (const auto &function : functions)
    if (function.callable == callable)
      return &function;
  return nullptr;
}

namespace {
// Struct v0 Closure S4: the shared authoritative TypeSemantics query of
// the flow lattice well-formedness/join authority — program type context
// when supplied (builtin intrinsic + finalized nominal), intrinsic
// builtin-only otherwise. Never a guessed permission.
[[nodiscard]] std::optional<TypeSemantics>
authoritativeSemanticsFor(SemanticType type,
                          const SourceProgramTypeContext *typeContext) {
  if (typeContext != nullptr) {
    const auto semantics = typeContext->typeSemantics(type);
    if (semantics.has_value())
      return semantics;
  }
  return intrinsicTypeSemantics(type);
}
} // namespace

namespace {

[[nodiscard]] bool recomputeSourceFlowEnvironmentWellFormed(
    const SourceFlowEnvironment &environment,
    const SourceProgramTypeContext *typeContext) {
  if (!isDataflowEnvironmentWellFormed(coreEnvironment(environment)))
    return false;
  const auto bindings = environment.bindings();
  for (std::size_t index = 1; index < bindings.size(); ++index)
    if (!(bindings[index - 1].core.binding < bindings[index].core.binding))
      return false;
  for (const auto &binding : bindings)
    if (!isSourceBindingFlowFactWellFormedCanonical(
            binding, [typeContext](SemanticType type) {
              return authoritativeSemanticsFor(type, typeContext);
            }))
      return false;
  return true;
}

bool isSourceFlowEnvironmentWellFormedImpl(
    const SourceFlowEnvironment &environment,
    const SourceProgramTypeContext *typeContext,
    Qv006ResearchCallSite callSite,
    bool allowCertificate) {
  using Clock = std::chrono::steady_clock;
  const bool detail = tool::PerfDetail::enabled();
  const auto queryStart = detail ? std::optional{Clock::now()} : std::nullopt;
  if (detail) {
    ++tool::PerfDetail::flowWellformedCalls;
    ++tool::PerfDetail::qv006Queries;
  }

  const auto fullRecompute = [&](bool verifyOnly) {
    const auto start = detail ? std::optional{Clock::now()} : std::nullopt;
    const bool result =
        recomputeSourceFlowEnvironmentWellFormed(environment, typeContext);
    std::uint64_t elapsed = 0;
    if (start.has_value()) {
      elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    Clock::now() - *start)
                    .count();
      tool::PerfDetail::qv006ReferenceFullValidationNs += elapsed;
      if (verifyOnly)
        ++tool::PerfDetail::qv006VerifyRecomputes;
      else
        ++tool::PerfDetail::qv006FullRecomputes;
    }
    return std::pair{result, elapsed};
  };

  const auto runR1Shadow = [&](bool authoritative,
                               std::uint64_t authoritativeNs) {
    if (!tool::PerfDetail::qv006ResearchEnabled())
      return;
    tool::PerfDetail::qv006AuthoritativeNs += authoritativeNs;
    const auto authority = Qv006ResearchAccess::authority(typeContext);
    const auto bindingCount = environment.size();
    auto shadow = Qv006ResearchAccess::lookup(
        environment, authority, bindingCount, callSite, authoritative,
        authoritativeNs);
    bool cached = shadow.value;
    if (!shadow.hit) {
      const auto seedStart = Clock::now();
      cached =
          recomputeSourceFlowEnvironmentWellFormed(environment, typeContext);
      tool::PerfDetail::qv006ShadowSeedRecomputeNs +=
          std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                               seedStart)
              .count();
      Qv006ResearchAccess::insert(environment, authority, callSite, cached);
    }
    ++tool::PerfDetail::qv006ShadowComparisons;
    if (cached == authoritative)
      return;
    ++tool::PerfDetail::qv006ShadowMismatches;
    const char *site = callSite == Qv006ResearchCallSite::JoinLeft
                           ? "join-left"
                           : callSite == Qv006ResearchCallSite::JoinRight
                                 ? "join-right"
                                 : "direct";
    std::cerr << "DUALJ_QV006_SHADOW_MISMATCH arena="
              << Qv006ResearchAccess::arenaIdentity(environment)
              << " state=" << environment.stateId().value()
              << " authority=" << authority << " B=" << bindingCount
              << " call_site=" << site << " cached=" << cached
              << " authoritative=" << authoritative << "\n";
    std::abort();
  };

  const auto mode = sourceFlowValidationMode();
  if (mode == SourceFlowValidationMode::Reference || !allowCertificate) {
    const auto [reference, elapsed] = fullRecompute(false);
    runR1Shadow(reference, elapsed);
    if (queryStart.has_value())
      tool::PerfDetail::flowWellformedNs +=
          std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                               *queryStart)
              .count();
    return reference;
  }

  const auto fastStart = detail ? std::optional{Clock::now()} : std::nullopt;
  const auto queryAuthority =
      typeContext != nullptr ? typeContext->flowValidationAuthority()
                             : SourceFlowValidationAuthority::intrinsicOnly();
  const bool compatible = queryAuthority &&
                          FlowValidationAccess::authorityMatches(
                              environment, queryAuthority);
  const auto certificate = compatible
                               ? FlowValidationAccess::validation(environment)
                               : FlowStateValidation::Unknown;
  bool fast = false;
  std::uint64_t fastReferenceNs = 0;
  switch (certificate) {
  case FlowStateValidation::Valid:
    fast = true;
    if (detail)
      ++tool::PerfDetail::qv006CertificateValidHits;
    break;
  case FlowStateValidation::Invalid:
    fast = false;
    if (detail)
      ++tool::PerfDetail::qv006CertificateInvalidHits;
    break;
  case FlowStateValidation::Unknown: {
    if (detail) {
      ++tool::PerfDetail::qv006UnknownFallbacks;
      ++tool::PerfDetail::qv006ProvenanceCounts[static_cast<std::size_t>(
          FlowStateValidationOrigin::FullRecompute)];
    }
    const auto fallback = fullRecompute(false);
    fast = fallback.first;
    fastReferenceNs = fallback.second;
    break;
  }
  }
  if (fastStart.has_value())
    tool::PerfDetail::qv006ValidatedQueryNs +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                             *fastStart)
            .count();

  if (mode == SourceFlowValidationMode::Validated) {
    if (tool::PerfDetail::qv006ResearchEnabled() && fastReferenceNs == 0) {
      const auto reference = fullRecompute(true);
      runR1Shadow(reference.first, reference.second);
      if (reference.first != fast)
        std::abort();
    } else if (tool::PerfDetail::qv006ResearchEnabled()) {
      runR1Shadow(fast, fastReferenceNs);
    }
    if (queryStart.has_value())
      tool::PerfDetail::flowWellformedNs +=
          std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                               *queryStart)
              .count();
    return fast;
  }

  const auto [reference, referenceNs] = fullRecompute(true);
  runR1Shadow(reference, referenceNs);
  if (fast != reference) {
    if (detail)
      ++tool::PerfDetail::qv006VerifyMismatches;
    const auto info = inspectSourceFlowValidationCertificate(environment);
    const char *site = callSite == Qv006ResearchCallSite::JoinLeft
                           ? "join-left"
                           : callSite == Qv006ResearchCallSite::JoinRight
                                 ? "join-right"
                                 : "direct";
    std::cerr << "DUALJ_QV006_VERIFY_MISMATCH function="
              << FlowValidationAccess::functionId(environment)
              << " arena=" << info.arenaIdentity << " state=" << info.stateId
              << " B=" << info.bindingCount
              << " provenance=" << static_cast<unsigned>(info.origin)
              << " validation=" << static_cast<unsigned>(info.validation)
              << " call_site=" << site << " fast=" << fast
              << " reference=" << reference << "\n";
    std::abort();
  }
  if (queryStart.has_value())
    tool::PerfDetail::flowWellformedNs +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                             *queryStart)
            .count();
  return reference;
}

std::optional<SourceFlowEnvironment>
joinSourceFlowEnvironmentsImpl(const SourceFlowEnvironment &lhs,
                               const SourceFlowEnvironment &rhs,
                               const SourceProgramTypeContext *typeContext) {
  if (tool::PerfDetail::enabled())
    ++tool::PerfDetail::flowJoinCalls;
  tool::PerfDetail::Timer joinTimer(tool::PerfDetail::flowJoinNs);
  if (tool::PerfDetail::qv006ResearchEnabled())
    Qv006ResearchAccess::observePair(
        lhs, rhs, Qv006ResearchAccess::authority(typeContext));
  const bool sameArena = lhs.sharesArenaWith(rhs);
  if (!isSourceFlowEnvironmentWellFormedImpl(
          lhs, typeContext, Qv006ResearchCallSite::JoinLeft, sameArena) ||
      !isSourceFlowEnvironmentWellFormedImpl(
          rhs, typeContext, Qv006ResearchCallSite::JoinRight, sameArena))
    return std::nullopt;
  if (sameArena)
    return lhs.structurallyJoin(rhs);
  const auto joinedCore =
      joinDataflowEnvironments(coreEnvironment(lhs), coreEnvironment(rhs));
  if (!joinedCore.has_value())
    return std::nullopt;
  SourceFlowEnvironment result = lhs;
  for (const auto &core : joinedCore->bindings) {
    const auto left = find(lhs, core.binding);
    const auto right = find(rhs, core.binding);
    auto causes = joinCauses(left->absentCauses, right->absentCauses);
    if (core.init == InitState::Initialized)
      causes = {};
    FlowValidationAccess::setCrossArena(result, SourceBindingFlowFact{
        core, causes, left->declarationSpan,
        joinOwnership(left->ownership, right->ownership),
        joinIdentityStates(left->lifetimeRoot, right->lifetimeRoot),
        joinCapabilityValidity(left->capabilityValidity,
                               right->capabilityValidity)});
  }
  return result;
}

SourceNormalFlow joinSourceNormalFlowsImpl(
    const SourceNormalFlow &lhs, const SourceNormalFlow &rhs,
    const SourceProgramTypeContext *typeContext) {
  if (!lhs.reachable())
    return rhs;
  if (!rhs.reachable())
    return lhs;
  const auto joined = joinSourceFlowEnvironmentsImpl(*lhs.environment,
                                                     *rhs.environment,
                                                     typeContext);
  return joined.has_value() ? SourceNormalFlow::reachable(*joined)
                            : SourceNormalFlow::noNormalFlow();
}

} // namespace

bool isSourceFlowEnvironmentWellFormed(
    const SourceFlowEnvironment &environment,
    const SourceProgramTypeContext &typeContext) {
  return isSourceFlowEnvironmentWellFormedImpl(environment, &typeContext);
}

bool isSourceFlowEnvironmentWellFormedIntrinsicOnly(
    const SourceFlowEnvironment &environment) {
  return isSourceFlowEnvironmentWellFormedImpl(environment, nullptr);
}

std::optional<SourceFlowEnvironment>
joinSourceFlowEnvironments(const SourceFlowEnvironment &lhs,
                           const SourceFlowEnvironment &rhs,
                           const SourceProgramTypeContext &typeContext) {
  return joinSourceFlowEnvironmentsImpl(lhs, rhs, &typeContext);
}

std::optional<SourceFlowEnvironment>
joinSourceFlowEnvironmentsIntrinsicOnly(const SourceFlowEnvironment &lhs,
                                        const SourceFlowEnvironment &rhs) {
  return joinSourceFlowEnvironmentsImpl(lhs, rhs, nullptr);
}

SourceNormalFlow
joinSourceNormalFlows(const SourceNormalFlow &lhs, const SourceNormalFlow &rhs,
                      const SourceProgramTypeContext &typeContext) {
  return joinSourceNormalFlowsImpl(lhs, rhs, &typeContext);
}

SourceNormalFlow
joinSourceNormalFlowsIntrinsicOnly(const SourceNormalFlow &lhs,
                                   const SourceNormalFlow &rhs) {
  return joinSourceNormalFlowsImpl(lhs, rhs, nullptr);
}

SourceControlFlowAnalysisResult
analyzeSourceControlFlow(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext) {
  return detail::analyzeSourceControlFlowImpl(syntax, lexical, authority, {},
                                              constructions, &typeContext);
}

SourceControlFlowAnalysisResult
analyzeSourceControlFlowIntrinsicOnly(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const SourceNominalConstructionResolution *constructions) {
  return detail::analyzeSourceControlFlowImpl(syntax, lexical, authority, {},
                                              constructions, nullptr);
}

SourceControlFlowAnalysisResult
analyzeSourceControlFlow(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext) {
  return detail::analyzeSourceControlFlowImpl(syntax, lexical, authority,
                                              declaredContracts, constructions,
                                              &typeContext);
}

SourceControlFlowAnalysisResult
analyzeSourceControlFlowIntrinsicOnly(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions) {
  return detail::analyzeSourceControlFlowImpl(syntax, lexical, authority,
                                              declaredContracts, constructions,
                                              nullptr);
}

namespace detail {

SourceControlFlowAnalysisResult
analyzeSourceControlFlowImpl(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceAuthorityObservationRecorder *observationRecorder) {
  SourceControlFlowAnalysisResult result;
  for (const auto &root : syntax.roots) {
    if (root->kind != SourceSyntaxKind::Function)
      continue;
    const auto *callable = lexical.findCallable(root->span);
    if (callable == nullptr)
      continue;
    const semantics::CanonicalCallableContract *declared = nullptr;
    if (callable->declaration.has_value())
      if (const auto *declaration =
              lexical.findDeclaration(*callable->declaration))
        if (declaration->symbol.has_value())
          for (const auto &[symbol, contract] : declaredContracts)
            if (symbol == *declaration->symbol) {
              declared = &contract;
              break;
            }
    const auto start = tool::PerfDetail::enabled()
                           ? std::optional{std::chrono::steady_clock::now()}
                           : std::nullopt;
    result.functions.push_back(
        FunctionAnalyzer{lexical, authority, *root, *callable, declared,
                         constructions, typeContext, observationRecorder}
            .run());
    if (start.has_value() &&
        tool::PerfDetail::currentAnalysisPass ==
            tool::PerfDetail::AnalysisPass::resultProduction)
      tool::PerfDetail::emitFunction(
          "flow_ns_production", callable->id.value(), "ns",
          static_cast<std::uint64_t>(
              std::chrono::duration_cast<std::chrono::nanoseconds>(
                  std::chrono::steady_clock::now() - *start)
                  .count()));
  }
  return result;
}

std::optional<SourceControlFlowFunctionResult>
analyzeSourceFunctionControlFlowImpl(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceAuthorityObservationRecorder *observationRecorder) {
  if (function.kind != SourceSyntaxKind::Function)
    return std::nullopt;
  const auto *callable = lexical.findCallable(function.span);
  if (callable == nullptr)
    return std::nullopt;
  return FunctionAnalyzer{lexical, authority, function, *callable, declared,
                          constructions, typeContext, observationRecorder}
      .run();
}

} // namespace detail

std::optional<SourceControlFlowFunctionResult>
analyzeSourceFunctionControlFlow(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext) {
  return detail::analyzeSourceFunctionControlFlowImpl(
      function, lexical, authority, declared, constructions, &typeContext);
}

std::optional<SourceControlFlowFunctionResult>
analyzeSourceFunctionControlFlowIntrinsicOnly(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions) {
  return detail::analyzeSourceFunctionControlFlowImpl(
      function, lexical, authority, declared, constructions, nullptr);
}

} // namespace dualj::source
