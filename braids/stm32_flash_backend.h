// Restricted STM32F103 medium-density storage page backend. SAVE uses only
// the typed SnapshotBackend after audio is parked.
#ifndef BRAIDS_STM32_FLASH_BACKEND_H_
#define BRAIDS_STM32_FLASH_BACKEND_H_

#include "braids/global_storage.h"
#include "braids/snapshot_backend.h"

namespace braids {
namespace stm32_flash_backend {

enum Error {
  kNone, kInvalidAddress, kUnaligned, kProtected, kClockUnavailable,
  kControllerBusy, kControllerLocked, kControllerMode, kProgramNotErased,
  kProgramError, kWriteProtectionError, kTimeout, kVerificationError
};

// A controller can be replaced by a RAM model in native tests. All addresses
// are absolute flash addresses; implementations must enforce the same bounds.
class Controller {
 public:
  virtual const uint8_t* PageView(uint32_t page_address) const = 0;
  virtual bool Erase(uint32_t page_address) = 0;
  virtual bool Program(uint32_t address, uint16_t value) = 0;
  virtual bool Read(uint32_t address, uint16_t* value) const = 0;
  virtual Error error() const = 0;
};

bool IsStoragePage(uint32_t address);
bool IsStorageHalfword(uint32_t address);
// Medium-density FLASH_WRPR uses bit 31 for pages 124..127 (active low).
bool IsWriteProtected(uint32_t wrpr, uint32_t address);
// Does not start an operation. After a timeout, keep audio parked until this
// reports that FLASH is idle and the controller has been locked again.
bool LockControllerIfIdle();

// Direct FPEC implementation. Never instantiate from startup or audio ISR.
class FpecController : public Controller {
 public:
  FpecController() : error_(kNone), faulted_(false) { }
  virtual const uint8_t* PageView(uint32_t page_address) const;
  virtual bool Erase(uint32_t page_address);
  virtual bool Program(uint32_t address, uint16_t value);
  virtual bool Read(uint32_t address, uint16_t* value) const;
  virtual Error error() const { return error_; }
 private:
  bool Begin(uint32_t address);
  bool Wait(uint32_t limit);
  bool End(bool success);
  bool Protected(uint32_t address) const;
  mutable Error error_;
  bool faulted_;
};

// Two typed views of the same four-page controller. No page buffers in RAM.
class SnapshotBackend : public snapshot_backend::PageBackend {
 public:
  explicit SnapshotBackend(Controller& controller) : controller_(controller) { }
  virtual const uint8_t* PageView(snapshot_reader::Bank bank) const;
  virtual bool ErasePage(snapshot_reader::Bank bank);
  virtual bool ProgramHalfword(snapshot_reader::Bank bank, uint16_t offset,
                               uint16_t value);
  virtual bool ReadHalfword(snapshot_reader::Bank bank, uint16_t offset,
                            uint16_t* value) const;
 private:
  Controller& controller_;
};

class GlobalBackend : public global_storage::PageBackend {
 public:
  explicit GlobalBackend(Controller& controller) : controller_(controller) { }
  virtual const uint8_t* PageView(global_storage::Bank bank) const;
  virtual bool ErasePage(global_storage::Bank bank);
  virtual bool ProgramHalfword(global_storage::Bank bank, uint16_t offset,
                               uint16_t value);
  virtual bool ReadHalfword(global_storage::Bank bank, uint16_t offset,
                            uint16_t* value) const;
 private:
  Controller& controller_;
};

}  // namespace stm32_flash_backend
}  // namespace braids
#endif  // BRAIDS_STM32_FLASH_BACKEND_H_
