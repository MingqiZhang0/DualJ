#ifndef DUALJ_RUNTIME_REFERENCEEXECUTIONCONTEXT_H
#define DUALJ_RUNTIME_REFERENCEEXECUTIONCONTEXT_H

#include "DualJ/Runtime/ReferenceRuntimeValue.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dualj::runtime {

// ---------------------------------------------------------------------
// Step 240-C runtime entity model: slots, frames, and the semantic
// cleanup ledger. These are DISTINCT runtime entities:
//
//   runtime slot          -- one Binding/parameter carrier of one frame.
//                            State: Empty / Present(owned) /
//                            Present(borrowed). Authority (ownership)
//                            attaches to the CARRIER, never to the value
//                            identity: the SAME V moves between carriers
//                            without any identity change.
//   runtime frame         -- one callable activation: dense slots, result
//                            staging carrier, control state.
//   cleanup ledger        -- the ONE authority over cleanup obligations.
//                            Obligations are created ONLY when the
//                            prepared TypeSemantics.requiresCleanup fact
//                            says so (projected from analysis -- never
//                            re-derived from Copy/Move/Consume at
//                            runtime). The Step-240 supported type subset
//                            is cleanup-free, so the executor creates zero
//                            obligations today; the ledger architecture is
//                            fully exercised by the ledger unit tests.
// ---------------------------------------------------------------------

// One dense runtime carrier. Its state is engine-owned and must remain
// consistent with the prepared program's proven dataflow facts; every
// contradiction is an EngineFault, never a source diagnostic.
struct ReferenceRuntimeSlot {
  enum class State : std::uint8_t {
    Empty,
    PresentOwned,    // value present; this carrier owns cleanup authority
    PresentBorrowed, // value present; no cleanup authority (borrowed entry)
  };

  State state = State::Empty;
  RuntimeValueInstanceId value{0}; // valid iff state != Empty

  [[nodiscard]] bool present() const { return state != State::Empty; }
};

// One callable activation frame.
struct ReferenceFrame {
  std::vector<ReferenceRuntimeSlot> slots; // dense: prepared slot layout
  ReferenceRuntimeSlot staging;            // result staging carrier
  bool stagedUnit = false;                 // staged result is Unit
};

// The semantic cleanup ledger (Step 240 section 28). Cleanup authority is
// a distinct runtime entity: obligations are value-identity-anchored and
// carrier-tracked, with exactly-one-transfer and exactly-one-retirement
// invariants enforced eagerly. The reference executor consults the
// PREPARED TypeSemantics.requiresCleanup projection to decide whether an
// obligation exists -- it never infers cleanup from Copy/Move/Consume.
class ReferenceCleanupLedger {
public:
  struct Obligation {
    RuntimeValueInstanceId value;
    bool active = true;
    std::uint64_t carrierSlot = 0; // runtime slot index carrying the duty
    std::uint64_t transferCount = 0;
  };

  // Creates an active obligation. Fails when an obligation for the same
  // value identity already exists (no double establishment).
  [[nodiscard]] std::optional<std::string>
  establish(RuntimeValueInstanceId value, std::uint64_t carrierSlot);

  // Transfers the active obligation to another carrier. Fails when the
  // obligation is missing, already retired, or the expected carrier does
  // not currently hold it (exactly-one transfer responsibility).
  [[nodiscard]] std::optional<std::string>
  transfer(RuntimeValueInstanceId value, std::uint64_t fromCarrier,
           std::uint64_t toCarrier);

  // Retires an active obligation. Fails on a missing obligation, on a
  // wrong carrier, and on a double retirement -- the impossible
  // double-cleanup event is reported as an engine-invariant violation.
  [[nodiscard]] std::optional<std::string>
  retire(RuntimeValueInstanceId value, std::uint64_t carrierSlot);

  // "Empty" means no OUTSTANDING cleanup duty. Retired entries are
  // discharged history (kept for exactly-one-retirement detection), so
  // they never keep the ledger non-empty at program termination.
  [[nodiscard]] bool empty() const { return activeCount() == 0; }

  [[nodiscard]] std::size_t activeCount() const {
    std::size_t count = 0;
    for (const auto &entry : entries_)
      if (entry.active)
        ++count;
    return count;
  }

  // Storage-lifetime closeout: the ledger keeps ACTIVE duties plus a
  // BOUNDED window of recently retired tombstones (for in-flight
  // exactly-one-retirement detection). Older retired entries are
  // evicted, so long-running workloads never grow ledger metadata
  // linearly; a later retire/transfer on an evicted duty still fails
  // closed as "unknown". Event history lives in the execution trace,
  // never in the active ledger.
  static constexpr std::size_t kRetiredTombstoneWindow = 256;

  // TEST-ONLY introspection (.duj source has no access).
  [[nodiscard]] std::size_t entryCount() const { return entries_.size(); }
  [[nodiscard]] std::size_t retiredCount() const {
    return entries_.size() - activeCount();
  }

  [[nodiscard]] const Obligation *
  find(RuntimeValueInstanceId value) const;

private:
  std::vector<Obligation> entries_;
};

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_REFERENCEEXECUTIONCONTEXT_H
