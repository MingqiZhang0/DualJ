#ifndef DUALJ_RUNTIME_RUNTIMEVALUEROOTACCOUNTING_H
#define DUALJ_RUNTIME_RUNTIMEVALUEROOTACCOUNTING_H

#include "DualJ/Runtime/ReferenceRuntimeValue.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace dualj::runtime {

// RM-R1 shadow categories. These are verification provenance, never source
// semantics and never RuntimeValueStore lookup/reclamation authority.
enum class RuntimeValueOwnerRootKind : std::uint8_t {
  Evaluator,
  Slot,
  Staging,
};

enum class RuntimeValueBorrowPinKind : std::uint8_t {
  SourceRead,
  BorrowedSlot,
  TemporaryAccess,
};

struct RuntimeValueRootAccountingSnapshot {
  std::uint64_t totalMinted = 0;
  std::size_t retainedStoreEntries = 0;
  // RM-R2: production live-store high water. Post-reclamation this must
  // track the addressable live working set (bounded), while totalMinted
  // keeps growing with execution history.
  std::size_t highWaterRetainedStoreEntries = 0;

  std::size_t currentOwnerRoots = 0;
  std::size_t currentEvaluatorRoots = 0;
  std::size_t currentSlotOwnerRoots = 0;
  std::size_t currentStagingRoots = 0;
  std::size_t currentBorrowPins = 0;
  std::size_t currentCleanupPins = 0;
  std::size_t currentAggregateEdges = 0;
  std::size_t currentRootedValueInstances = 0;
  std::size_t transitiveAddressableValueInstances = 0;
  std::size_t currentOrphanMintedValues = 0;

  std::size_t highWaterOwnerRoots = 0;
  std::size_t highWaterBorrowPins = 0;
  std::size_t highWaterAggregateEdges = 0;
  std::size_t highWaterAddressableValues = 0;

  std::size_t activeCleanupDuties = 0;
  std::uint64_t transitionCount = 0;
  std::uint64_t atomicOwnerTransfers = 0;
  std::uint64_t partialFailureValues = 0;
  std::uint64_t unwindRetiredValues = 0;
  bool consistent = true;
  std::string error;
};

// Explicit-verification-only addressability model. The production store keeps
// every entry exactly as before; this class retains only active/pending shadow
// records and erases SHADOW records when their modeled lifetime ends.
class RuntimeValueRootAccounting final
    : public RuntimeValueStoreResearchObserver {
public:
  void valueMinted(
      RuntimeValueInstanceId value, RuntimeStoredValueKind kind,
      std::span<const RuntimeValueInstanceId> aggregateChildren) override;

  void publishOwner(RuntimeValueInstanceId value,
                    RuntimeValueOwnerRootKind kind);
  void transferOwner(RuntimeValueInstanceId value,
                     RuntimeValueOwnerRootKind from,
                     RuntimeValueOwnerRootKind to);
  void releaseOwner(RuntimeValueInstanceId value,
                    RuntimeValueOwnerRootKind kind);

  void beginBorrow(RuntimeValueInstanceId value,
                   RuntimeValueBorrowPinKind kind);
  void transferBorrow(RuntimeValueInstanceId value,
                      RuntimeValueBorrowPinKind from,
                      RuntimeValueBorrowPinKind to);
  void endBorrow(RuntimeValueInstanceId value,
                 RuntimeValueBorrowPinKind kind);

  void establishCleanupPin(RuntimeValueInstanceId value);
  void transferCleanupPin(RuntimeValueInstanceId value);
  void retireCleanupPin(RuntimeValueInstanceId value);

  [[nodiscard]] std::uint64_t mintCheckpoint() const { return totalMinted_; }
  void abandonUnpublishedAfter(std::uint64_t checkpoint);

  // Whole-execution exceptional unwind is a lifetime-domain boundary, not a
  // sequence of semantic cleanup events. This closes shadow state only and
  // records how many addressable/pending values the store destructor will
  // release; it never mutates RuntimeValueStore.
  void closeExecutionUnwind();

  [[nodiscard]] RuntimeValueRootAccountingSnapshot snapshot(
      const RuntimeValueStorePopulation &store,
      std::size_t activeCleanupDuties, bool requireClosed) const;

  [[nodiscard]] bool consistent() const { return error_.empty(); }
  [[nodiscard]] const std::string &error() const { return error_; }

private:
  enum class State : std::uint8_t {
    Unpublished,
    PendingAggregateEdge,
    Live,
  };

  struct Record {
    RuntimeStoredValueKind kind = RuntimeStoredValueKind::Scalar;
    State state = State::Unpublished;
    std::array<std::uint8_t, 3> ownerRoots{};
    std::array<std::uint8_t, 3> borrowPins{};
    std::uint8_t cleanupPins = 0;
    std::optional<std::uint64_t> parent;
    std::vector<std::uint64_t> children;
  };

  [[nodiscard]] static std::size_t ownerIndex(RuntimeValueOwnerRootKind kind);
  [[nodiscard]] static std::size_t borrowIndex(RuntimeValueBorrowPinKind kind);
  [[nodiscard]] static std::size_t ownerRootCount(const Record &record);
  [[nodiscard]] static std::size_t borrowPinCount(const Record &record);

  [[nodiscard]] Record *find(RuntimeValueInstanceId value);
  [[nodiscard]] const Record *find(RuntimeValueInstanceId value) const;
  void setError(std::string error);
  void updateHighWater();

  void makeTreePending(std::uint64_t value);
  void activateTree(std::uint64_t value);
  void abandonTree(std::uint64_t value);
  [[nodiscard]] bool validateRetireTree(
      std::uint64_t value, std::vector<std::uint64_t> &visiting) const;
  void retireTree(std::uint64_t value, bool removeDirectOwner,
                  RuntimeValueOwnerRootKind directKind);

  [[nodiscard]] bool verifyGraph(std::string &error) const;

  std::unordered_map<std::uint64_t, Record> active_;
  std::uint64_t totalMinted_ = 0;
  std::size_t currentOwnerRoots_ = 0;
  std::array<std::size_t, 3> ownerRootsByKind_{};
  std::size_t currentBorrowPins_ = 0;
  std::size_t currentCleanupPins_ = 0;
  std::size_t currentAggregateEdges_ = 0;
  std::size_t currentRootedValues_ = 0;
  std::size_t currentAddressableValues_ = 0;
  std::size_t currentOrphans_ = 0;

  std::size_t highWaterOwnerRoots_ = 0;
  std::size_t highWaterBorrowPins_ = 0;
  std::size_t highWaterAggregateEdges_ = 0;
  std::size_t highWaterAddressableValues_ = 0;

  std::uint64_t transitionCount_ = 0;
  std::uint64_t atomicOwnerTransfers_ = 0;
  std::uint64_t partialFailureValues_ = 0;
  std::uint64_t unwindRetiredValues_ = 0;
  bool unwindClosed_ = false;
  std::string error_;
};

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_RUNTIMEVALUEROOTACCOUNTING_H
