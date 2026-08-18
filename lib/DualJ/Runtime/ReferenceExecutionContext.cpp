#include "DualJ/Runtime/ReferenceExecutionContext.h"

namespace dualj::runtime {

std::optional<std::string>
ReferenceCleanupLedger::establish(RuntimeValueInstanceId value,
                                  std::uint64_t carrierSlot) {
  for (const auto &entry : entries_)
    if (entry.value == value)
      return "double establishment of a cleanup obligation";
  entries_.push_back(Obligation{value, true, carrierSlot, 0});
  return std::nullopt;
}

std::optional<std::string>
ReferenceCleanupLedger::transfer(RuntimeValueInstanceId value,
                                 std::uint64_t fromCarrier,
                                 std::uint64_t toCarrier) {
  for (auto &entry : entries_) {
    if (entry.value != value)
      continue;
    if (!entry.active)
      return "transfer of a retired cleanup obligation";
    if (entry.carrierSlot != fromCarrier)
      return "cleanup obligation carrier mismatch on transfer";
    entry.carrierSlot = toCarrier;
    ++entry.transferCount;
    return std::nullopt;
  }
  return "transfer of an unknown cleanup obligation";
}

std::optional<std::string>
ReferenceCleanupLedger::retire(RuntimeValueInstanceId value,
                               std::uint64_t carrierSlot) {
  for (auto &entry : entries_) {
    if (entry.value != value)
      continue;
    if (!entry.active)
      return "double cleanup retirement of an obligation";
    if (entry.carrierSlot != carrierSlot)
      return "cleanup obligation carrier mismatch on retirement";
    entry.active = false;
    // Bound the retired-tombstone window: evict the OLDEST retired
    // entries beyond the cap. Active duties are never evicted.
    std::size_t retired = retiredCount();
    if (retired > kRetiredTombstoneWindow) {
      for (auto it = entries_.begin(); it != entries_.end();) {
        if (it->active) {
          ++it;
          continue;
        }
        it = entries_.erase(it);
        if (--retired <= kRetiredTombstoneWindow)
          break;
      }
    }
    return std::nullopt;
  }
  return "retirement of an unknown cleanup obligation";
}

const ReferenceCleanupLedger::Obligation *
ReferenceCleanupLedger::find(RuntimeValueInstanceId value) const {
  for (const auto &entry : entries_)
    if (entry.value == value)
      return &entry;
  return nullptr;
}

} // namespace dualj::runtime
