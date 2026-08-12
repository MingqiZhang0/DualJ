#ifndef DUALJ_SEMANTICS_CLEANUPDOMAINSEMANTICS_H
#define DUALJ_SEMANTICS_CLEANUPDOMAINSEMANTICS_H

#include "DualJ/Semantics/SemanticState.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace dualj::semantics {

// Static lexical cleanup metadata. This deliberately does not enter the
// BindingFact dataflow lattice.
struct CleanupScopeSemantic {
  CleanupScopeId scope;
  std::optional<CleanupScopeId> parent;

  friend constexpr bool operator==(
      const CleanupScopeSemantic&,
      const CleanupScopeSemantic&) = default;
};

struct BindingCleanupDomain {
  BindingId binding;
  CleanupScopeId scope;

  friend constexpr bool operator==(
      const BindingCleanupDomain&,
      const BindingCleanupDomain&) = default;
};

struct CleanupScopeActivity {
  CleanupScopeId scope;
  bool active;

  friend constexpr bool operator==(
      const CleanupScopeActivity&,
      const CleanupScopeActivity&) = default;
};

// Dependencies are anchored to semantic value identity, never a carrier.
struct ValueLifetimeDependency {
  ValueInstanceId dependent;
  ValueInstanceId source;
  CleanupScopeId dependentScope;
  bool live;

  friend constexpr bool operator==(
      const ValueLifetimeDependency&,
      const ValueLifetimeDependency&) = default;
};

[[nodiscard]] constexpr std::optional<std::size_t>
findCleanupScope(
    std::span<const CleanupScopeSemantic> scopes,
    CleanupScopeId scope) {
  for (std::size_t i = 0; i < scopes.size(); ++i) {
    if (scopes[i].scope == scope)
      return i;
  }
  return std::nullopt;
}

[[nodiscard]] constexpr bool
isCleanupScopeHierarchyWellFormed(
    std::span<const CleanupScopeSemantic> scopes) {
  for (std::size_t i = 0; i < scopes.size(); ++i) {
    for (std::size_t j = i + 1; j < scopes.size(); ++j) {
      if (scopes[i].scope == scopes[j].scope)
        return false;
    }

    if (!scopes[i].parent.has_value())
      continue;

    if (*scopes[i].parent == scopes[i].scope ||
        !findCleanupScope(scopes, *scopes[i].parent).has_value())
      return false;
  }

  // A parent chain longer than the number of nodes contains a cycle.
  for (const auto& start : scopes) {
    auto cursor = start.parent;
    std::size_t traversed = 0;
    while (cursor.has_value()) {
      if (++traversed > scopes.size())
        return false;
      const auto index = findCleanupScope(scopes, *cursor);
      if (!index.has_value())
        return false;
      cursor = scopes[*index].parent;
    }
  }

  return true;
}

[[nodiscard]] constexpr bool
isBindingCleanupDomainsWellFormed(
    std::span<const BindingCleanupDomain> bindings,
    std::span<const CleanupScopeSemantic> scopes) {
  if (!isCleanupScopeHierarchyWellFormed(scopes))
    return false;

  for (std::size_t i = 0; i < bindings.size(); ++i) {
    if (!findCleanupScope(scopes, bindings[i].scope).has_value())
      return false;
    for (std::size_t j = i + 1; j < bindings.size(); ++j) {
      if (bindings[i].binding == bindings[j].binding)
        return false;
    }
  }
  return true;
}

[[nodiscard]] constexpr bool
isCleanupScopeActivityWellFormed(
    std::span<const CleanupScopeActivity> activity,
    std::span<const CleanupScopeSemantic> scopes) {
  if (!isCleanupScopeHierarchyWellFormed(scopes))
    return false;
  for (std::size_t i = 0; i < activity.size(); ++i) {
    if (!findCleanupScope(scopes, activity[i].scope).has_value())
      return false;
    for (std::size_t j = i + 1; j < activity.size(); ++j) {
      if (activity[i].scope == activity[j].scope)
        return false;
    }
  }
  return true;
}

[[nodiscard]] constexpr bool
isCleanupScopeActive(
    std::span<const CleanupScopeActivity> activity,
    CleanupScopeId scope) {
  for (const auto& item : activity) {
    if (item.scope == scope)
      return item.active;
  }
  return false;
}

[[nodiscard]] constexpr bool
isCleanupScopeAncestorOrSame(
    std::span<const CleanupScopeSemantic> scopes,
    CleanupScopeId ancestor,
    CleanupScopeId descendant) {
  if (!isCleanupScopeHierarchyWellFormed(scopes))
    return false;

  auto cursor = std::optional<CleanupScopeId>{descendant};
  while (cursor.has_value()) {
    if (*cursor == ancestor)
      return true;
    const auto index = findCleanupScope(scopes, *cursor);
    if (!index.has_value())
      return false;
    cursor = scopes[*index].parent;
  }
  return false;
}

enum class CleanupDomainRehomeKind : std::uint8_t {
  SameDomain,
  DestinationIsAncestor,
  DestinationIsDescendant,
  SiblingOrDisconnected,
};

[[nodiscard]] constexpr std::optional<CleanupDomainRehomeKind>
classifyCleanupDomainRehome(
    std::span<const CleanupScopeSemantic> scopes,
    CleanupScopeId source,
    CleanupScopeId destination) {
  if (!isCleanupScopeHierarchyWellFormed(scopes) ||
      !findCleanupScope(scopes, source).has_value() ||
      !findCleanupScope(scopes, destination).has_value())
    return std::nullopt;

  if (source == destination)
    return CleanupDomainRehomeKind::SameDomain;

  if (isCleanupScopeAncestorOrSame(scopes, destination, source))
    return CleanupDomainRehomeKind::DestinationIsAncestor;

  if (isCleanupScopeAncestorOrSame(scopes, source, destination))
    return CleanupDomainRehomeKind::DestinationIsDescendant;

  return CleanupDomainRehomeKind::SiblingOrDisconnected;
}

[[nodiscard]] constexpr bool
areValueLifetimeDependenciesWellFormed(
    std::span<const ValueLifetimeDependency> dependencies,
    std::span<const CleanupScopeSemantic> scopes) {
  if (!isCleanupScopeHierarchyWellFormed(scopes))
    return false;
  for (std::size_t i = 0; i < dependencies.size(); ++i) {
    const auto& dependency = dependencies[i];
    if (dependency.dependent == dependency.source ||
        !findCleanupScope(scopes, dependency.dependentScope).has_value())
      return false;
    for (std::size_t j = i + 1; j < dependencies.size(); ++j) {
      if (dependency.dependent == dependencies[j].dependent &&
          dependency.source == dependencies[j].source)
        return false;
    }
  }
  return true;
}

[[nodiscard]] constexpr std::optional<CleanupScopeId>
cleanupDomainForBinding(
    std::span<const BindingCleanupDomain> bindings,
    BindingId binding) {
  for (const auto& item : bindings) {
    if (item.binding == binding)
      return item.scope;
  }
  return std::nullopt;
}

[[nodiscard]] constexpr bool
newCleanupDomainOutlivesLiveDependents(
    ValueInstanceId value,
    CleanupScopeId newDomain,
    std::span<const ValueLifetimeDependency> dependencies,
    std::span<const CleanupScopeSemantic> scopes) {
  if (!areValueLifetimeDependenciesWellFormed(dependencies, scopes))
    return false;

  for (const auto& dependency : dependencies) {
    if (!dependency.live || dependency.source != value)
      continue;

    if (!isCleanupScopeAncestorOrSame(
            scopes,
            newDomain,
            dependency.dependentScope))
      return false;
  }

  return true;
}

struct CleanupDomainMoveResult {
  BindingFact source;
  BindingFact destination;
  ValueInstanceId movedValue;
  CleanupObligation cleanup;
  CleanupDomainRehomeKind rehome;
  UninitializedDiagnosticFact sourceDiagnostic;

  friend constexpr bool operator==(
      const CleanupDomainMoveResult&,
      const CleanupDomainMoveResult&) = default;
};

// Add cleanup-domain authority around the existing scope-erased Move kernel.
// Sibling moves are not accepted because this layer has no CFG authority to
// prove a sibling destination active on the same path.
[[nodiscard]] constexpr std::optional<CleanupDomainMoveResult>
moveAndRehomeCleanupResponsibility(
    std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const CleanupScopeSemantic> scopes,
    std::span<const BindingCleanupDomain> bindingDomains,
    std::span<const CleanupScopeActivity> activity,
    std::span<const ValueLifetimeDependency> dependencies,
    const BindingFact& source,
    const BindingFact& destination) {
  if (!isBindingCleanupDomainsWellFormed(bindingDomains, scopes) ||
      !isCleanupScopeActivityWellFormed(activity, scopes) ||
      !areValueLifetimeDependenciesWellFormed(dependencies, scopes))
    return std::nullopt;

  const auto sourceScope = cleanupDomainForBinding(
      bindingDomains,
      source.binding);
  const auto destinationScope = cleanupDomainForBinding(
      bindingDomains,
      destination.binding);
  if (!sourceScope.has_value() || !destinationScope.has_value() ||
      !isCleanupScopeActive(activity, *destinationScope))
    return std::nullopt;

  const auto rehome = classifyCleanupDomainRehome(
      scopes,
      *sourceScope,
      *destinationScope);
  if (!rehome.has_value() ||
      *rehome == CleanupDomainRehomeKind::SiblingOrDisconnected)
    return std::nullopt;

  const auto moved = moveBindingIdentityIntoUninitialized(
      values,
      source,
      destination);
  if (!moved.has_value())
    return std::nullopt;

  if (!newCleanupDomainOutlivesLiveDependents(
          moved->movedValue,
          *destinationScope,
          dependencies,
          scopes))
    return std::nullopt;

  const auto transferred = transferActiveCleanupCarrierForMove(
      cleanup,
      moved->movedValue,
      source.binding,
      destination.binding);
  if (!transferred.has_value() ||
      transferred->scope != *sourceScope)
    return std::nullopt;

  return CleanupDomainMoveResult{
      moved->source,
      moved->destination,
      moved->movedValue,
      CleanupObligation{
          transferred->value,
          *destinationScope,
          transferred->carrier,
          true,
      },
      *rehome,
      moved->sourceDiagnostic,
  };
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_CLEANUPDOMAINSEMANTICS_H
