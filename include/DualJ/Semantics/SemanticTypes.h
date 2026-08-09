#ifndef DUALJ_SEMANTICS_SEMANTICTYPES_H
#define DUALJ_SEMANTICS_SEMANTICTYPES_H

#include <compare>
#include <cstdlib>
#include <cstdint>
#include <optional>

namespace dualj::semantics {

enum class MvmTypeKind : std::uint8_t {
  Float64,
  Int64,
  Bool,
  VectorFloat64,
};

enum class AssignmentMode : std::uint8_t {
  Copy,
  Move,
};

enum class InitState : std::uint8_t {
  Uninitialized,
  Initialized,
  MaybeInitialized,
};

[[nodiscard]] constexpr AssignmentMode
assignmentModeForType(MvmTypeKind type) {
  switch (type) {
  case MvmTypeKind::Float64:
  case MvmTypeKind::Int64:
  case MvmTypeKind::Bool:
    return AssignmentMode::Copy;

  case MvmTypeKind::VectorFloat64:
    return AssignmentMode::Move;
  }

  std::abort();
}

[[nodiscard]] constexpr bool
requiresCleanupForType(MvmTypeKind type) {
  switch (type) {
  case MvmTypeKind::Float64:
  case MvmTypeKind::Int64:
  case MvmTypeKind::Bool:
    return false;

  case MvmTypeKind::VectorFloat64:
    return true;
  }

  std::abort();
}

template <typename Tag>
class StrongId {
public:
  constexpr explicit StrongId(std::uint64_t value) : value_(value) {}

  [[nodiscard]] constexpr std::uint64_t value() const {
    return value_;
  }

  friend constexpr bool operator==(StrongId, StrongId) = default;
  friend constexpr auto operator<=>(StrongId, StrongId) = default;

private:
  std::uint64_t value_;
};

struct BindingIdTag;
struct ValueInstanceIdTag;
struct StorageObjectIdTag;
struct CleanupScopeIdTag;
struct StagingIdTag;

using BindingId = StrongId<BindingIdTag>;
using ValueInstanceId = StrongId<ValueInstanceIdTag>;
using StorageObjectId = StrongId<StorageObjectIdTag>;
using CleanupScopeId = StrongId<CleanupScopeIdTag>;
using StagingId = StrongId<StagingIdTag>;

class IdentityState {
public:
  enum class Kind : std::uint8_t {
    None,
    Exact,
    Choice,
    Unknown,
  };

  [[nodiscard]] static constexpr IdentityState none() {
    return IdentityState{Kind::None, std::nullopt};
  }

  [[nodiscard]] static constexpr IdentityState exact(ValueInstanceId value) {
    return IdentityState{Kind::Exact, value};
  }

  [[nodiscard]] static constexpr IdentityState choice() {
    return IdentityState{Kind::Choice, std::nullopt};
  }

  [[nodiscard]] static constexpr IdentityState unknown() {
    return IdentityState{Kind::Unknown, std::nullopt};
  }

  [[nodiscard]] constexpr Kind kind() const {
    return kind_;
  }

  [[nodiscard]] constexpr bool isExact() const {
    return kind_ == Kind::Exact;
  }

  [[nodiscard]] constexpr std::optional<ValueInstanceId> exactValue() const {
    return value_;
  }

  friend constexpr bool operator==(IdentityState, IdentityState) = default;

private:
  constexpr IdentityState(Kind kind,
                          std::optional<ValueInstanceId> value)
      : kind_(kind), value_(value) {}

  Kind kind_;
  std::optional<ValueInstanceId> value_;
};

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_SEMANTICTYPES_H
