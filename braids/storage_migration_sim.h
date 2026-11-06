// Explicit, simulated-only migration of the original Braids settings region.
#ifndef BRAIDS_STORAGE_MIGRATION_SIM_H_
#define BRAIDS_STORAGE_MIGRATION_SIM_H_

#include "braids/global_storage.h"
#include "braids/snapshot_backend.h"

namespace braids {
namespace storage_migration_sim {

enum State {
  kLegacy,
  kInterrupted,
  kNew,
  kInvalid,
  kConflict,
  kGlobalSingle,
  kGlobalPair,
  kSnapshotSingle,
  kSnapshotPairUnmarked,
  kNewDamaged
};

enum StepResult {
  kStepProgress,
  kStepComplete,
  kStepInvalidEvidence,
  kStepAmbiguous,
  kStepBackendMismatch,
  kStepWriteFailure,
  kStepConflict
};

// Caller owns region and both backends. The backends must map exactly to the
// four pages in region; no physical address or FLASH register is accessed.
class Migration {
 public:
  Migration(uint8_t region[global_storage::kStorageSize],
            global_storage::PageBackend& global_backend,
            snapshot_backend::PageBackend& snapshot_backend)
      : region_(region), global_backend_(global_backend),
        snapshot_backend_(snapshot_backend) { }

  State Inspect() const;
  // One persistent transition per call: global A/B, then snapshot A/B.
  // expected_data must be the 96 bytes from an independently verified backup.
  // Retry after a simulated power loss with the same evidence.
  StepResult Advance(uint8_t expected_index,
                     const uint8_t expected_data[global_storage::kDataSize]);

  // Policy for a future integration: every legacy Settings write is forbidden
  // during migration, including after a reset. This simulator never calls it.
  bool LegacyWritePermitted() const { return false; }

 private:
  bool BackendsMatch() const;
  bool LegacyEvidenceMatches(uint8_t index, const uint8_t* data,
                             bool allow_interrupted_history) const;
  bool SnapshotEmpty(snapshot_reader::Bank bank) const;
  StepResult InitializeSnapshot(snapshot_reader::Bank bank,
                                uint32_t generation);

  uint8_t* region_;
  global_storage::PageBackend& global_backend_;
  snapshot_backend::PageBackend& snapshot_backend_;
};

}  // namespace storage_migration_sim
}  // namespace braids

#endif  // BRAIDS_STORAGE_MIGRATION_SIM_H_
