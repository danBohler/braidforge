// Copyright 2012 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// User interface.

#ifndef BRAIDS_UI_H_
#define BRAIDS_UI_H_

#include "stmlib/stmlib.h"

#include "stmlib/ui/event_queue.h"

#include "braids/drivers/display.h"
#include "braids/drivers/encoder.h"
#include "braids/settings.h"
#include "braids/snapshot_codec.h"
#include "braids/audio_runtime_sync.h"

namespace braids {
namespace snapshot_backend { class PageBackend; }

enum UiMode {
  MODE_SPLASH,
  MODE_EDIT,
  MODE_MENU,
  MODE_CALIBRATION_STEP_1,
  MODE_CALIBRATION_STEP_2,
  MODE_MARQUEE_EDITOR,
  MODE_STORAGE_ERROR,
  MODE_PRESET_CAROUSEL,
  MODE_PRESET_BROWSER,
  MODE_PRESET_SHAPE_EDIT,
  MODE_PRESET_UNAVAILABLE,
  MODE_PRESET_SAVE_CONFIRM,
  MODE_PRESET_SAVE_SELECT,
  MODE_PRESET_SAVE_ERROR,
  MODE_PRESET_SAVE_BUSY,
  MODE_PRESET_SAVE_UNCERTAIN,
  MODE_PRESET_SAVE_SPI_FAULT,
  MODE_PRESET_RANDOM
};

class Ui {
 public:
  Ui() { }
  ~Ui() { }
  
  void Init();
  void Poll();
  void DoEvents();
  void FlushEvents();
  // Called only after storage and audio fade-in have finished.
  void FinishSave(bool success, bool uncertain);
  // TIM1 remains parked until the user explicitly requests SPI recovery.
  void ShowSpiFault();
  void ShowFlashFault();
  uint8_t audio_trigger_delay() const {
    return trigger_delay_for_audio_.ReadFromTim1();
  }
#ifndef APPLICATION
  // Host-only dependency injection for transactional simulated saves.
  void SetSimulatedSaveBackend(snapshot_backend::PageBackend* backend) {
    save_backend_ = backend;
  }
  void SetRandomSeedForTesting(uint32_t seed) {
    random_state_ = seed ? seed : 0x9e3779b9UL;
    random_seeded_ = true;
  }
#endif
  void Print(const char* text) {
    display_.Print(text);
  }
  void PrintDebugInteger(uint16_t x) {
    char buffer[5];
    buffer[4] = '\0';
    for (uint16_t i = 0; i < 4; ++i) {
      buffer[3 - i] = '0' + (x % 10);
      x /= 10;
    }
    Print(buffer);
  }
  
  inline void UpdateCv(
      int16_t cv_param,
      int16_t cv_color,
      int16_t cv_pitch,
      int16_t cv_fm) {
    ++cv_epoch_;  // Odd while TIM1 updates the combined ADC readings.
    cv_[0] = cv_param;
    cv_[1] = cv_color;
    cv_[2] = cv_pitch;
    cv_[3] = cv_fm;
    ++cv_epoch_;
  }
  
  inline void StepMarquee() {
    marquee_step_++;
    blink_ = true;
  }
  
  inline bool paques() const {
    return mode_ == MODE_MENU && \
        setting_ == SETTING_MARQUEE && \
        settings.paques();
  }
  
  // Overrides oscillator shape display when in meta mode.
  inline void set_meta_shape(MacroOscillatorShape shape) {
    meta_shape_ = shape;
  }
  
 private:
  void OnIncrement(const stmlib::Event& event);
  void OnClick();
  void OnLongClick();
  void RefreshDisplay();
  void PrintSlot(uint8_t slot, bool dirty, bool empty);
  void EditShape(uint8_t shape);
  void ConfirmSave();
  void ReadCvPair(int16_t* timbre, int16_t* color) const;
  void SeedRandom();
  uint32_t NextRandomWord();
  void GenerateRandom();

  stmlib::EventQueue<16> queue_;
  
  uint32_t encoder_press_time_;
  bool inhibit_further_switch_events_;
  
  int16_t value_;
  uint8_t sub_clock_;
  
  volatile UiMode mode_;  // Main writes; SysTick/Poll observes BUSY.
  int16_t setting_index_;
  Setting setting_;
  
  Display display_;
  Encoder encoder_;
  
  int16_t adc_code_c2_;
  int16_t adc_code_min_[2];
  volatile uint8_t cv_epoch_;
  volatile int16_t cv_[4];
  
  uint8_t splash_frame_;
  uint8_t marquee_step_;
  uint8_t marquee_character_;
  bool marquee_dirty_character_;
  bool blink_;
  
  MacroOscillatorShape meta_shape_;
  uint32_t display_epoch_;
  TriggerDelaySnapshot trigger_delay_for_audio_;
  uint8_t carousel_index_;
  uint8_t browser_slot_;
  uint8_t save_target_slot_;
  bool confirm_yes_;
  uint32_t random_state_;
  uint8_t random_mode_;
  bool random_seeded_;
#ifndef APPLICATION
  snapshot_backend::PageBackend* save_backend_;
#endif

  DISALLOW_COPY_AND_ASSIGN(Ui);
};

}  // namespace braids

#endif // BRAIDS_UI_H_
