// Transactional snapshot save using a caller-supplied page backend.

#ifndef BRAIDS_SNAPSHOT_WRITER_H_
#define BRAIDS_SNAPSHOT_WRITER_H_

#include "braids/snapshot_backend.h"

namespace braids {
namespace snapshot_writer {

enum SaveResult {
  kSaveOk,
  kSaveInvalidArgument,
  kSaveInvalidSnapshot,
  kSaveNoActiveBank,
  kSaveConflict,
  kSaveEraseFailure,
  kSaveProgramFailure,
  kSaveVerifyFailure,
  kSaveCrcFailure,
  // Commit may have succeeded despite a backend/readback error. Do not read
  // FLASH until the controller is confirmed idle; diagnose after restart.
  kSaveCommitFailure,
  kSavePostCommitFailure,
  kSaveReopenFailure
};

// Requires an already valid bank. Never initializes two empty banks.
// Only the inactive bank is erased/programmed. The reader is reopened after
// success; on failure before commit its previously selected bank remains valid.
SaveResult SaveSlot(snapshot_backend::PageBackend& backend,
                    snapshot_reader::Reader* reader, uint8_t slot,
                    const snapshot_codec::Snapshot& snapshot);

}  // namespace snapshot_writer
}  // namespace braids

#endif  // BRAIDS_SNAPSHOT_WRITER_H_
