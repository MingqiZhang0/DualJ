#include "DualJ/Source/SourceProgramTypeContext.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace dualj::source {
namespace {

// The by-value nominal dependency graph: an edge i -> j means the
// schema of descriptor i contains a field whose type is (the canonical
// instance of) descriptor j, i.e. i contains j BY VALUE. Builtin fields
// produce no edge. v0 has no explicit indirection (box/ref/pointer)
// type, so every nominal field edge is a by-value edge; when explicit
// indirection arrives, an edge kind extends this representation and the
// recursion rule below keeps applying to by-value edges only.
struct NominalDependencyGraph {
  // descriptors are indexed by declaration order; edges[i] holds the
  // declaration indices of i's distinct nominal field types.
  std::vector<std::vector<std::size_t>> edges;
};

// Iterative Tarjan SCC over the graph, visiting nodes and edges in
// declaration order so the resulting diagnostics are deterministic.
// Each cyclic SCC (size > 1, or size 1 with a self edge) is reported
// through the callback exactly once.
template <typename CyclicCallback>
void forEachCyclicComponent(const NominalDependencyGraph& graph,
                            const std::vector<bool>& eligible,
                            CyclicCallback&& onCyclicComponent) {
  const std::size_t count = graph.edges.size();
  constexpr std::size_t unvisited = ~std::size_t{0};
  std::vector<std::size_t> indexOf(count, unvisited);
  std::vector<std::size_t> lowlink(count, 0);
  std::vector<bool> onStack(count, false);
  std::vector<std::size_t> stack;
  std::size_t nextIndex = 0;

  struct Frame {
    std::size_t node;
    std::size_t nextEdge;
  };
  std::vector<Frame> callStack;

  for (std::size_t start = 0; start < count; ++start) {
    if (!eligible[start] || indexOf[start] != unvisited)
      continue;

    indexOf[start] = lowlink[start] = nextIndex++;
    stack.push_back(start);
    onStack[start] = true;
    callStack.push_back(Frame{start, 0});

    while (!callStack.empty()) {
      Frame& frame = callStack.back();
      const std::size_t v = frame.node;
      if (frame.nextEdge < graph.edges[v].size()) {
        const std::size_t w = graph.edges[v][frame.nextEdge++];
        if (indexOf[w] == unvisited) {
          indexOf[w] = lowlink[w] = nextIndex++;
          stack.push_back(w);
          onStack[w] = true;
          callStack.push_back(Frame{w, 0});
        } else if (onStack[w]) {
          lowlink[v] = std::min(lowlink[v], indexOf[w]);
        }
        continue;
      }

      if (lowlink[v] == indexOf[v]) {
        std::vector<std::size_t> component;
        while (true) {
          const std::size_t w = stack.back();
          stack.pop_back();
          onStack[w] = false;
          component.push_back(w);
          if (w == v)
            break;
        }

        bool cyclic = component.size() > 1;
        if (!cyclic) {
          const std::size_t only = component.front();
          for (const std::size_t target : graph.edges[only])
            if (target == only) {
              cyclic = true;
              break;
            }
        }
        if (cyclic)
          onCyclicComponent(component);
      }

      callStack.pop_back();
      if (!callStack.empty()) {
        const std::size_t parent = callStack.back().node;
        lowlink[parent] = std::min(lowlink[parent], lowlink[v]);
      }
    }
  }
}

} // namespace

SourceFlowValidationAuthority::SourceFlowValidationAuthority(
    std::optional<semantics::TypeUniverseId> identity,
    std::map<semantics::SemanticType, semantics::TypeSemantics> nominal)
    : identity_(identity), nominal_(std::move(nominal)) {}

std::optional<semantics::TypeSemantics>
SourceFlowValidationAuthority::typeSemantics(
    semantics::SemanticType type) const {
  if (const auto intrinsic = semantics::intrinsicTypeSemantics(type);
      intrinsic.has_value())
    return intrinsic;
  const auto found = nominal_.find(type);
  return found == nominal_.end()
             ? std::nullopt
             : std::optional<semantics::TypeSemantics>{found->second};
}

std::shared_ptr<const SourceFlowValidationAuthority>
SourceFlowValidationAuthority::intrinsicOnly() {
  static const auto authority =
      std::shared_ptr<const SourceFlowValidationAuthority>(
          new SourceFlowValidationAuthority(
              std::nullopt, {}));
  return authority;
}

void SourceProgramTypeContext::freezeFlowValidationAuthority() {
  std::map<semantics::SemanticType, semantics::TypeSemantics> nominal;
  for (const auto &descriptor : descriptors_) {
    const auto type = semantics::SemanticType::nominal(descriptor.instance);
    if (const auto resolved = universe_.typeSemantics(type);
        resolved.has_value())
      nominal.emplace(type, *resolved);
  }
  flowValidationAuthority_ =
      std::shared_ptr<const SourceFlowValidationAuthority>(
          new SourceFlowValidationAuthority(identity(), std::move(nominal)));
}

const SourceNominalTypeDescriptor*
SourceProgramTypeContext::findNominalType(std::string_view name) const {
  const auto it = declarationsByName_.find(name);
  if (it == declarationsByName_.end())
    return nullptr;
  return &descriptors_[it->second];
}

std::optional<semantics::SemanticType>
SourceProgramTypeContext::resolveTypeSpelling(std::string_view name) const {
  if (const auto builtin = resolveBuiltinTypeSpelling(name);
      builtin.has_value())
    return semantics::SemanticType::builtin(*builtin);
  const auto* descriptor = findNominalType(name);
  if (descriptor == nullptr ||
      descriptor->state != SourceNominalFormationState::Finalized)
    return std::nullopt;
  return semantics::SemanticType::nominal(descriptor->instance);
}

void SourceProgramTypeContext::formNominalTypes(
    const SourceParseResult& parsed) {
  // One-shot: a context forms the nominal types of exactly one program.
  if (formationComplete_)
    return;
  formationComplete_ = true;

  // No nominal identity is formed over a syntactically broken program;
  // the parser already carries those diagnostics, and every nominal
  // semantics query stays unavailable.
  if (!parsed.complete()) {
    freezeFlowValidationAuthority();
    return;
  }

  const auto diagnose = [this](SourceNominalFormationDiagnosticKind kind,
                               SourceSpan span, std::string message) {
    diagnostics_.push_back(
        SourceNominalFormationDiagnostic{kind, span, std::move(message)});
  };

  // ------------------------------------------------------------------
  // Phase A: predeclaration.
  //
  // Every root-level nominal declaration receives its identities and its
  // type-namespace registration before ANY field type is resolved, so a
  // declaration may reference types declared textually later.
  // ------------------------------------------------------------------
  std::vector<const SourceSyntaxNode*> structNodes;
  for (const auto& root : parsed.roots) {
    if (root->kind != SourceSyntaxKind::StructDeclaration ||
        !root->nameSpan.has_value())
      continue;

    if (declarationsByName_.contains(root->text)) {
      diagnose(SourceNominalFormationDiagnosticKind::
                   DuplicateNominalTypeName,
               *root->nameSpan,
               "duplicate nominal type declaration '" + root->text + "'");
      continue;
    }

    const auto declaration = universe_.declareNominalType();
    const auto instance = universe_.canonicalInstance(declaration);
    if (!instance.has_value())
      // Unreachable: a fresh declaration in its own universe always
      // instantiates. Treated as internal infrastructure failure.
      std::abort();

    SourceNominalTypeDescriptor descriptor{
        declaration, *instance, root->text, *root->nameSpan, {},
        SourceNominalFormationState::Predeclared};
    declarationsByName_.emplace(descriptor.name, descriptors_.size());
    descriptors_.push_back(std::move(descriptor));
    structNodes.push_back(root.get());
  }

  // ------------------------------------------------------------------
  // Phase B1: field schema resolution.
  //
  // Spellings resolve against the builtin spelling table and the fully
  // predeclared type namespace. An unresolved spelling is an error,
  // never a phantom nominal, never a builtin default.
  // ------------------------------------------------------------------
  for (std::size_t i = 0; i < descriptors_.size(); ++i) {
    auto& descriptor = descriptors_[i];
    bool valid = true;
    for (const auto& field : structNodes[i]->fields) {
      if (!field.type.has_value())
        // Malformed field line; the parser already diagnosed it.
        continue;

      bool duplicate = false;
      for (const auto& existing : descriptor.fields)
        if (existing.name == field.name) {
          duplicate = true;
          break;
        }
      if (duplicate) {
        diagnose(SourceNominalFormationDiagnosticKind::DuplicateFieldName,
                 field.nameSpan,
                 "duplicate field '" + field.name + "' in nominal type '" +
                     descriptor.name + "'");
        valid = false;
        continue;
      }

      std::optional<semantics::SemanticType> resolved;
      if (const auto builtin =
              resolveBuiltinTypeSpelling(field.type->spelling);
          builtin.has_value()) {
        resolved = semantics::SemanticType::builtin(*builtin);
      } else if (const auto* target =
                     findNominalType(field.type->spelling);
                 target != nullptr) {
        resolved = semantics::SemanticType::nominal(target->instance);
      }

      if (!resolved.has_value()) {
        diagnose(SourceNominalFormationDiagnosticKind::UnknownFieldType,
                 field.type->span,
                 "unknown type '" + field.type->spelling +
                     "' in nominal type '" + descriptor.name + "'");
        valid = false;
        continue;
      }

      // Canonical declaration-scoped FieldId, derived from the already
      // authoritative declaration identity plus the resolved field's
      // semantic declaration-order ordinal. No independent field mint.
      // The ordinal is formed directly from the schema container's index
      // domain (std::size_t), losslessly -- no narrowing conversion.
      const semantics::FieldId fieldId{
          descriptor.declaration,
          semantics::FieldOrdinal{descriptor.fields.size()}};
      descriptor.fields.push_back(SourceNominalFieldSchema{
          fieldId, field.name, field.nameSpan, *resolved});
    }
    if (!valid)
      descriptor.state = SourceNominalFormationState::Invalid;
  }

  // ------------------------------------------------------------------
  // Phase B2: by-value dependency graph over the valid declarations.
  // ------------------------------------------------------------------
  const std::size_t count = descriptors_.size();
  std::map<semantics::TypeDeclarationId, std::size_t> indexByDeclaration;
  for (std::size_t i = 0; i < count; ++i)
    indexByDeclaration.emplace(descriptors_[i].declaration, i);

  NominalDependencyGraph graph;
  graph.edges.resize(count);
  for (std::size_t i = 0; i < count; ++i) {
    if (descriptors_[i].state != SourceNominalFormationState::Predeclared)
      continue;
    for (const auto& field : descriptors_[i].fields) {
      const auto nominal = field.type.asNominal();
      if (!nominal.has_value())
        continue;
      const auto targetDeclaration = universe_.declarationOf(*nominal);
      if (!targetDeclaration.has_value())
        continue;
      const std::size_t target = indexByDeclaration.at(*targetDeclaration);
      if (descriptors_[target].state !=
          SourceNominalFormationState::Predeclared)
        // Dependents of an already-invalid type are not graph edges;
        // their finalization fails closed through finalizeNominalType.
        continue;
      auto& out = graph.edges[i];
      if (std::find(out.begin(), out.end(), target) == out.end())
        out.push_back(target);
    }
  }

  // ------------------------------------------------------------------
  // Phase B3: recursive by-value cycle rejection (SCC).
  //
  // v0 rejects recursive cycles consisting entirely of by-value edges:
  // they have no finite formation. This is a source semantic rule; it
  // says nothing about any backend's lowering capabilities, and it does
  // not forbid future explicit-indirection recursion.
  // ------------------------------------------------------------------
  std::vector<bool> eligible(count, false);
  for (std::size_t i = 0; i < count; ++i)
    eligible[i] =
        descriptors_[i].state == SourceNominalFormationState::Predeclared;

  forEachCyclicComponent(
      graph, eligible, [this, &diagnose, &graph](
                           const std::vector<std::size_t>& component) {
        std::vector<bool> inComponent(descriptors_.size(), false);
        std::size_t start = component.front();
        for (const std::size_t member : component) {
          inComponent[member] = true;
          start = std::min(start, member);
          descriptors_[member].state =
              SourceNominalFormationState::Invalid;
        }

        // Reconstruct one concrete cycle path with source names for the
        // diagnostic: start at the earliest-declared member and follow
        // in-component edges (smallest target first) until start is
        // reached again.
        std::vector<std::size_t> path;
        path.push_back(start);
        std::vector<bool> visited(descriptors_.size(), false);
        visited[start] = true;
        const auto walk = [&](auto&& self,
                              std::size_t current) -> bool {
          for (const std::size_t target : graph.edges[current]) {
            if (!inComponent[target])
              continue;
            if (target == start) {
              path.push_back(start);
              return true;
            }
            if (visited[target])
              continue;
            visited[target] = true;
            path.push_back(target);
            if (self(self, target))
              return true;
            path.pop_back();
          }
          return false;
        };
        walk(walk, start);

        std::string message = "recursive by-value type cycle: ";
        for (std::size_t step = 0; step < path.size(); ++step) {
          if (step != 0)
            message += " -> ";
          message += descriptors_[path[step]].name;
        }
        diagnose(SourceNominalFormationDiagnosticKind::
                     RecursiveByValueTypeCycle,
                 descriptors_[start].nameSpan, std::move(message));
      });

  // ------------------------------------------------------------------
  // Phase B4: dependency-order finalization.
  //
  // Kahn's algorithm over the acyclic remainder, processed in
  // declaration order for determinism. finalizeNominalType commits the
  // derived semantics to the universe; it fails (without granting
  // anything) for any type whose nominal field did not finalize, which
  // is exactly how dependents of invalid types become invalid.
  // ------------------------------------------------------------------
  std::vector<std::size_t> pendingDependencies(count, 0);
  std::vector<std::vector<std::size_t>> dependents(count);
  for (std::size_t i = 0; i < count; ++i) {
    if (descriptors_[i].state != SourceNominalFormationState::Predeclared)
      continue;
    for (const std::size_t target : graph.edges[i]) {
      ++pendingDependencies[i];
      dependents[target].push_back(i);
    }
  }

  std::vector<std::size_t> ready;
  for (std::size_t i = 0; i < count; ++i)
    if (descriptors_[i].state == SourceNominalFormationState::Predeclared &&
        pendingDependencies[i] == 0)
      ready.push_back(i);

  for (std::size_t front = 0; front < ready.size(); ++front) {
    const std::size_t i = ready[front];
    auto& descriptor = descriptors_[i];

    std::vector<semantics::SemanticType> fieldTypes;
    fieldTypes.reserve(descriptor.fields.size());
    for (const auto& field : descriptor.fields)
      fieldTypes.push_back(field.type);

    const auto derived =
        universe_.finalizeNominalType(descriptor.instance, fieldTypes);
    // A nullopt here means a nominal dependency never finalized (it was
    // invalid): this type inherits invalidity and grants no permissions.
    descriptor.state = derived.has_value()
                           ? SourceNominalFormationState::Finalized
                           : SourceNominalFormationState::Invalid;
    if (!derived.has_value())
      continue;
    for (const std::size_t dependent : dependents[i])
      if (--pendingDependencies[dependent] == 0)
        ready.push_back(dependent);
  }

  // Anything still Predeclared was blocked by an invalid dependency;
  // it grants no permissions.
  for (auto& descriptor : descriptors_)
    if (descriptor.state == SourceNominalFormationState::Predeclared)
      descriptor.state = SourceNominalFormationState::Invalid;

  freezeFlowValidationAuthority();
}

const SourceNominalFieldSchema*
SourceProgramTypeContext::findField(semantics::FieldId id) const {
  for (const auto& descriptor : descriptors_) {
    if (descriptor.declaration != id.owner())
      continue;
    // Only a finalized declaration's schema is usable; an invalid or
    // still-forming declaration grants no field identity.
    if (descriptor.state != SourceNominalFormationState::Finalized)
      return nullptr;
    const std::size_t ordinal = id.ordinal().value();
    if (ordinal >= descriptor.fields.size())
      return nullptr;
    return &descriptor.fields[ordinal];
  }
  // Foreign owner: no declaration in this program carries this identity.
  return nullptr;
}

std::optional<semantics::SemanticType>
SourceProgramTypeContext::projectType(semantics::SemanticType rootType,
                                      const semantics::FieldPath& path) const {
  auto current = rootType;
  for (const auto segment : path) {
    const auto nominal = current.asNominal();
    if (!nominal.has_value())
      return std::nullopt; // builtin (or non-nominal) has no fields
    const auto declaration = universe_.declarationOf(*nominal);
    if (!declaration.has_value())
      return std::nullopt; // foreign / unresolved nominal instance
    if (segment.owner() != *declaration)
      return std::nullopt; // wrong owner: field belongs to another declaration
    const auto* field = findField(segment);
    if (field == nullptr)
      return std::nullopt; // invalid ordinal / non-finalized declaration
    current = field->type;
  }
  return current;
}

} // namespace dualj::source
