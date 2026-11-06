#include "braids/stm32_flash_backend.h"

#include "stm32f10x.h"

namespace braids {
namespace stm32_flash_backend {
namespace {

const uint32_t kFirstPage = 0x0801f000UL;
const uint32_t kLastByte = 0x0801ffffUL;
const uint32_t kPageSize = 1024;
const uint32_t kFlashKey1 = 0x45670123UL;
const uint32_t kFlashKey2 = 0xcdef89abUL;
// Poll counts, not time units. A later hardware task must measure the bound.
const uint32_t kErasePollLimit = 10000000UL;
const uint32_t kProgramPollLimit = 1000000UL;
const uint32_t kBusyPollLimit = 1000000UL;
const uint32_t kErrorFlags = FLASH_SR_PGERR | FLASH_SR_WRPRTERR;
const uint32_t kClearFlags = kErrorFlags | FLASH_SR_EOP;
const uint32_t kUnsafeModes = FLASH_CR_PG | FLASH_CR_PER | FLASH_CR_MER |
    FLASH_CR_OPTPG | FLASH_CR_OPTER;

uint32_t SnapshotAddress(snapshot_reader::Bank bank) {
  if (bank == snapshot_reader::kBankA) return 0x0801f400UL;
  if (bank == snapshot_reader::kBankB) return 0x0801fc00UL;
  return 0;
}

uint32_t GlobalAddress(global_storage::Bank bank) {
  if (bank == global_storage::kBankA) return 0x0801f000UL;
  if (bank == global_storage::kBankB) return 0x0801f800UL;
  return 0;
}

bool OffsetAllowed(uint16_t offset) {
  return (offset & 1) == 0 && offset <= kPageSize - 2;
}

}  // namespace

bool IsStoragePage(uint32_t address) {
  return address >= kFirstPage && address <= kLastByte &&
      (address & (kPageSize - 1)) == 0;
}

bool IsStorageHalfword(uint32_t address) {
  return address >= kFirstPage && address <= kLastByte - 1 &&
      (address & 1) == 0;
}

bool IsWriteProtected(uint32_t wrpr, uint32_t address) {
  return !IsStorageHalfword(address) || (wrpr & 0x80000000UL) == 0;
}

bool LockControllerIfIdle() {
  if (FLASH->SR & FLASH_SR_BSY) return false;
  FLASH->CR &= ~(FLASH_CR_PG | FLASH_CR_PER);
  FLASH->CR |= FLASH_CR_LOCK;
  return (FLASH->CR & FLASH_CR_LOCK) != 0;
}

const uint8_t* FpecController::PageView(uint32_t page_address) const {
  return IsStoragePage(page_address)
      ? reinterpret_cast<const uint8_t*>(page_address) : 0;
}

bool FpecController::Protected(uint32_t address) const {
  // Medium-density WRPR bit 31 covers pages 124..127, the whole 4 KiB area.
  return IsWriteProtected(FLASH->WRPR, address);
}

bool FpecController::Wait(uint32_t limit) {
  while (FLASH->SR & FLASH_SR_BSY) {
    if (limit-- == 0) {
      error_ = kTimeout;
      faulted_ = true;
      return false;
    }
  }
  uint32_t status = FLASH->SR;
  if (status & FLASH_SR_WRPRTERR) {
    error_ = kWriteProtectionError;
    return false;
  }
  if (status & FLASH_SR_PGERR) {
    error_ = kProgramError;
    return false;
  }
  return true;
}

bool FpecController::Begin(uint32_t address) {
  error_ = kNone;
  if (faulted_) { error_ = kTimeout; return false; }
  if (!IsStorageHalfword(address)) {
    error_ = (address & 1) ? kUnaligned : kInvalidAddress;
    return false;
  }
  if (!(RCC->CR & RCC_CR_HSION) || !(RCC->CR & RCC_CR_HSIRDY)) {
    error_ = kClockUnavailable;
    return false;
  }
  if (Protected(address)) { error_ = kProtected; return false; }
  uint32_t busy_limit = kBusyPollLimit;
  while (FLASH->SR & FLASH_SR_BSY) {
    if (busy_limit-- == 0) {
      error_ = kControllerBusy;
      faulted_ = true;
      return false;
    }
  }
  if (FLASH->CR & kUnsafeModes) { error_ = kControllerMode; return false; }
  if (FLASH->CR & FLASH_CR_LOCK) {
    FLASH->KEYR = kFlashKey1;
    FLASH->KEYR = kFlashKey2;
  }
  if (FLASH->CR & FLASH_CR_LOCK) {
    error_ = kControllerLocked;
    return false;
  }
  FLASH->SR = kClearFlags;  // W1C: old EOP and error flags.
  return true;
}

bool FpecController::End(bool success) {
  if (FLASH->SR & FLASH_SR_BSY) {
    error_ = kTimeout;
    faulted_ = true;
    // FLASH_CR cannot safely be changed while BSY. Do not start another op.
    return false;
  }
  FLASH->CR &= ~(FLASH_CR_PG | FLASH_CR_PER);
  FLASH->CR |= FLASH_CR_LOCK;
  return success;
}

bool FpecController::Erase(uint32_t page_address) {
  if (!IsStoragePage(page_address)) {
    error_ = kInvalidAddress;
    return false;
  }
  if (!Begin(page_address)) return false;
  FLASH->CR |= FLASH_CR_PER;
  FLASH->AR = page_address;
  FLASH->CR |= FLASH_CR_STRT;
  bool completed = Wait(kErasePollLimit);
  if (!End(completed)) return false;
  const volatile uint16_t* page =
      reinterpret_cast<const volatile uint16_t*>(page_address);
  for (uint16_t i = 0; i < kPageSize / 2; ++i) {
    if (page[i] != 0xffff) {
      error_ = kVerificationError;
      return false;
    }
  }
  return true;
}

bool FpecController::Program(uint32_t address, uint16_t value) {
  if (!IsStorageHalfword(address)) {
    error_ = (address & 1) ? kUnaligned : kInvalidAddress;
    return false;
  }
  if (!Begin(address)) return false;
  volatile uint16_t* destination = reinterpret_cast<volatile uint16_t*>(address);
  if (*destination != 0xffff) {
    error_ = kProgramNotErased;
    return End(false);
  }
  FLASH->CR |= FLASH_CR_PG;
  *destination = value;
  bool completed = Wait(kProgramPollLimit);
  if (!End(completed)) return false;
  if (*destination != value) {
    error_ = kVerificationError;
    return false;
  }
  return true;
}

bool FpecController::Read(uint32_t address, uint16_t* value) const {
  if (!value || !IsStorageHalfword(address)) {
    error_ = (address & 1) ? kUnaligned : kInvalidAddress;
    return false;
  }
  if (FLASH->SR & FLASH_SR_BSY) {
    error_ = kControllerBusy;
    return false;
  }
  *value = *reinterpret_cast<const volatile uint16_t*>(address);
  error_ = kNone;
  return true;
}

const uint8_t* SnapshotBackend::PageView(snapshot_reader::Bank bank) const {
  uint32_t address = SnapshotAddress(bank);
  return address ? controller_.PageView(address) : 0;
}

bool SnapshotBackend::ErasePage(snapshot_reader::Bank bank) {
  uint32_t address = SnapshotAddress(bank);
  return address && controller_.Erase(address);
}

bool SnapshotBackend::ProgramHalfword(snapshot_reader::Bank bank,
                                      uint16_t offset, uint16_t value) {
  uint32_t address = SnapshotAddress(bank);
  return address && OffsetAllowed(offset) &&
      controller_.Program(address + offset, value);
}

bool SnapshotBackend::ReadHalfword(snapshot_reader::Bank bank,
                                   uint16_t offset, uint16_t* value) const {
  uint32_t address = SnapshotAddress(bank);
  return address && OffsetAllowed(offset) &&
      controller_.Read(address + offset, value);
}

const uint8_t* GlobalBackend::PageView(global_storage::Bank bank) const {
  uint32_t address = GlobalAddress(bank);
  return address ? controller_.PageView(address) : 0;
}

bool GlobalBackend::ErasePage(global_storage::Bank bank) {
  uint32_t address = GlobalAddress(bank);
  return address && controller_.Erase(address);
}

bool GlobalBackend::ProgramHalfword(global_storage::Bank bank,
                                    uint16_t offset, uint16_t value) {
  uint32_t address = GlobalAddress(bank);
  return address && OffsetAllowed(offset) &&
      controller_.Program(address + offset, value);
}

bool GlobalBackend::ReadHalfword(global_storage::Bank bank,
                                 uint16_t offset, uint16_t* value) const {
  uint32_t address = GlobalAddress(bank);
  return address && OffsetAllowed(offset) &&
      controller_.Read(address + offset, value);
}

}  // namespace stm32_flash_backend
}  // namespace braids
