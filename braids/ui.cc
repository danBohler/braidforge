#include "braids/cursus_engine.h"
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

#include "braids/ui.h"
#include "braids/audio_save_transition.h"
#include "braids/snapshot_engine.h"

#include <cstring>

#include "stmlib/system/system_clock.h"
#include "stmlib/utils/random.h"

namespace braids {

using namespace stmlib;

const uint32_t kEncoderLongPressTime = 800;
const uint8_t kCarouselCount = 4;

namespace {

uint8_t WrapIndex(uint8_t current, int32_t increment, uint8_t count) {
  int32_t next = (static_cast<int32_t>(current) + increment % count) % count;
  if (next < 0) next += count;
  return static_cast<uint8_t>(next);
}

uint8_t ClampSlot(uint8_t current, int32_t increment) {
  const int64_t next = static_cast<int64_t>(current) + increment;
  if (next <= 0) return 0;
  if (next >= snapshot_codec::kSlotCount - 1) {
    return snapshot_codec::kSlotCount - 1;
  }
  return static_cast<uint8_t>(next);
}

}  // namespace

uint8_t StepSelectableShape(uint8_t shape, int16_t increment) {
  const int8_t direction = increment < 0 ? -1 : 1;
  uint16_t steps = increment < 0 ? -static_cast<int32_t>(increment) : increment;
  if (steps > MACRO_OSC_SHAPE_LAST) steps = MACRO_OSC_SHAPE_LAST;
  while (steps--) {
    int16_t candidate = shape;
    do {
      candidate += direction;
    } while (candidate >= 0 &&
             candidate < MACRO_OSC_SHAPE_LAST &&
             !IsShapeSelectable(static_cast<uint8_t>(candidate)));
    if (candidate < 0 || candidate >= MACRO_OSC_SHAPE_LAST) break;
    shape = static_cast<uint8_t>(candidate);
  }
  return shape;
}

void Ui::Init() {
  trigger_delay_for_audio_.Publish(settings.trig_delay());
  encoder_.Init();
  display_.Init();
  queue_.Init();
  encoder_press_time_ = 0;
  inhibit_further_switch_events_ = false;
  cv_epoch_ = 0;
  sub_clock_ = 0;
  value_ = 0;
  mode_ = MODE_SPLASH;
  setting_ = SETTING_OSCILLATOR_SHAPE;
  setting_index_ = 0;
  carousel_index_ = 0;
  browser_slot_ = 0;
  save_target_slot_ = 0;
  confirm_yes_ = false;
  random_state_ = 0;
  random_mode_ = 0;
  random_seeded_ = false;
#ifndef APPLICATION
  save_backend_ = 0;
#endif
  display_epoch_ = system_clock.milliseconds();
}

void Ui::Poll() {
  system_clock.Tick();  // Tick global ms counter.
  ++sub_clock_;
  encoder_.Debounce();
  if (mode_ == MODE_PRESET_SAVE_BUSY) {
    // Consume physical motion while BUSY; no deferred click on release.
    inhibit_further_switch_events_ = true;
    if ((sub_clock_ & 1) == 0) display_.Refresh();
    return;
  }
  if (encoder_.just_pressed()) {
    encoder_press_time_ = system_clock.milliseconds();
    inhibit_further_switch_events_ = false;
  } 
  if (!inhibit_further_switch_events_) {
    if (encoder_.pressed()) {
      uint32_t duration = system_clock.milliseconds() - encoder_press_time_;
      if (duration >= kEncoderLongPressTime) {
        queue_.AddEvent(CONTROL_ENCODER_LONG_CLICK, 0, 0);
        inhibit_further_switch_events_ = true;
      }
    } else if (encoder_.released()) {
      queue_.AddEvent(CONTROL_ENCODER_CLICK, 0, 0);
    }
  }
  // The Rev 2 encoder phases are opposite to the original Braids panel.
  int32_t increment = -encoder_.increment();
  if (increment != 0) {
    queue_.AddEvent(CONTROL_ENCODER, 0, increment);
  }
  
  if ((sub_clock_ & 1) == 0) {
    display_.Refresh();
  }
}

void Ui::FlushEvents() {
  queue_.Flush();
}

void Ui::PrintSlot(uint8_t slot, bool dirty, bool empty) {
  if (slot >= snapshot_codec::kSlotCount) {
    display_.Print("ERR ");
    return;
  }
  char text[5] = "PR01";
  const uint8_t number = slot + 1;
  if (empty) {
    text[0] = 'E';
    text[1] = '0' + number / 10;
    text[2] = '0' + number % 10;
    text[3] = ' ';
  } else {
    text[2] = '0' + number / 10;
    text[3] = '0' + number % 10;
  }
  (void)dirty;
  display_.Print(text);
}

void Ui::EditShape(uint8_t shape) {
  if (!IsShapeSelectable(shape)) return;
  if (snapshot_engine.has_active_snapshot()) {
    snapshot_engine.SetShape(shape);
  } else if (snapshot_engine.selected_empty()) {
    int16_t timbre_adc;
    int16_t color_adc;
    ReadCvPair(&timbre_adc, &color_adc);
    snapshot_engine.BeginFromEmpty(
        shape, timbre_adc, color_adc, settings);
  } else {
    settings.SetValue(SETTING_OSCILLATOR_SHAPE, shape);
  }
}

void Ui::ReadCvPair(int16_t* timbre, int16_t* color) const {
  uint8_t first;
  uint8_t second;
  do {
    first = cv_epoch_;
    *timbre = cv_[0];
    *color = cv_[1];
    second = cv_epoch_;
  } while ((first & 1) || first != second);
}

void Ui::ConfirmSave() {
  if (save_target_slot_ >= snapshot_codec::kSlotCount ||
      snapshot_engine.audio_muted()) {
    mode_ = MODE_PRESET_SAVE_ERROR;
    return;
  }
  int16_t timbre_adc;
  int16_t color_adc;
  ReadCvPair(&timbre_adc, &color_adc);
  snapshot_codec::Snapshot first = { 0, 0, 0, { 0 } };
  const snapshot_codec::Snapshot* active = snapshot_engine.active_snapshot();
  if (!active || snapshot_engine.transient()) {
    first.shape = snapshot_engine.shape_or(settings.shape());
    first.name[0] = 'P';
    first.name[1] = '0' + (save_target_slot_ + 1) / 10;
    first.name[2] = '0' + (save_target_slot_ + 1) % 10;
    active = &first;
  }
  if (!IsShapePlayable(active->shape)) {
    mode_ = MODE_PRESET_SAVE_ERROR;
    return;
  }
#ifdef APPLICATION
  if (!settings.CanWriteSnapshots() ||
      snapshot_engine.open_status() != snapshot_reader::kOpenReady ||
      snapshot_engine.save_fault_latched()) {
    mode_ = MODE_PRESET_SAVE_ERROR;
    return;
  }
  if (!audio_save_transition.BeginCapture(
          *active, save_target_slot_,
          snapshot_engine.Parameter(0, timbre_adc, settings),
          snapshot_engine.Parameter(1, color_adc, settings),
          timbre_adc, color_adc)) {
    mode_ = MODE_PRESET_SAVE_ERROR;
    return;
  }
  FlushEvents();
  mode_ = MODE_PRESET_SAVE_BUSY;
#else
  snapshot_backend::PageBackend* backend = save_backend_;
  // cv_[0..1] are the last completed combined pot/CV ADC scan, not separate
  // pot positions or an exact sample of the currently sounding audio block.
  snapshot_codec::Snapshot candidate = *active;
  candidate.timbre = snapshot_engine.Parameter(0, timbre_adc, settings);
  candidate.color = snapshot_engine.Parameter(1, color_adc, settings);
  SnapshotSaveResult result = snapshot_engine.SaveCapturedSlot(
      backend, save_target_slot_, candidate, timbre_adc, color_adc, settings);
  if (result == kSnapshotSaveOk) {
    mode_ = MODE_PRESET_CAROUSEL;
    carousel_index_ = 0;
  } else {
    mode_ = MODE_PRESET_SAVE_ERROR;
  }
#endif
}

void Ui::FinishSave(bool success, bool uncertain) {
  if (mode_ != MODE_PRESET_SAVE_BUSY) return;
  FlushEvents();
  mode_ = uncertain ? MODE_PRESET_SAVE_UNCERTAIN :
      success ? MODE_PRESET_CAROUSEL : MODE_PRESET_SAVE_ERROR;
  if (success) carousel_index_ = 0;
  display_epoch_ = system_clock.milliseconds();
  RefreshDisplay();
}

void Ui::ShowSpiFault() {
  FlushEvents();
  mode_ = MODE_PRESET_SAVE_SPI_FAULT;
  display_epoch_ = system_clock.milliseconds();
  RefreshDisplay();
}

void Ui::ShowFlashFault() {
  FlushEvents();
  mode_ = MODE_PRESET_SAVE_SPI_FAULT;
  display_epoch_ = system_clock.milliseconds();
  RefreshDisplay();
}

void Ui::SeedRandom() {
  if (random_seeded_) return;
  // Human timing and live ADC noise vary between boots. This is a musical
  // seed, not a source of cryptographic entropy or a persistent value.
  uint32_t seed = system_clock.milliseconds() ^ stmlib::Random::state();
  seed ^= static_cast<uint32_t>(static_cast<uint16_t>(cv_[0])) << 16;
  seed ^= static_cast<uint16_t>(cv_[1]);
  random_state_ = seed ? seed : 0x9e3779b9UL;
  random_seeded_ = true;
}

uint32_t Ui::NextRandomWord() {
  SeedRandom();
  uint32_t value = random_state_;
  value ^= value << 13;
  value ^= value >> 17;
  value ^= value << 5;
  random_state_ = value;
  return value;
}

void Ui::GenerateRandom() {
  const snapshot_codec::Snapshot* active =
      snapshot_engine.active_snapshot();
  if (active == 0) {
    mode_ = MODE_PRESET_UNAVAILABLE;
    return;
  }
  uint8_t shape = active->shape;
  if (random_mode_ == 1) {
    uint8_t count = 0;
    for (uint8_t id = 0; id < MACRO_OSC_SHAPE_LAST; ++id) {
      if (IsShapeSelectable(id)) ++count;
    }
    if (count == 0) {
      mode_ = MODE_PRESET_UNAVAILABLE;
      return;
    }
    uint8_t index = NextRandomWord() % count;
    for (uint8_t id = 0; id < MACRO_OSC_SHAPE_LAST; ++id) {
      if (IsShapeSelectable(id)) {
        if (index == 0) {
          shape = id;
          break;
        }
        --index;
      }
    }
  }
  const uint16_t timbre = static_cast<uint16_t>(NextRandomWord() >> 17);
  uint16_t color = static_cast<uint16_t>(NextRandomWord() >> 17);
  if (shape == active->shape && timbre == active->timbre &&
      color == active->color) {
    color ^= 1;
  }
  if (!snapshot_engine.ApplyRandomized(
      shape, timbre, color, cv_[0], cv_[1], settings)) {
    mode_ = MODE_PRESET_UNAVAILABLE;
  }
}

void Ui::RefreshDisplay() {
  switch (mode_) {
    case MODE_PRESET_RANDOM: {
      const uint32_t elapsed = system_clock.milliseconds() - display_epoch_;
      if (((elapsed / 1000) & 1) == 0) {
        display_.Print(random_mode_ == 0 ? "RONE" : "RALL");
      } else {
        const uint8_t shape = snapshot_engine.shape_or(settings.shape());
        display_.Print(IsShapePlayable(shape)
            ? settings.metadata(SETTING_OSCILLATOR_SHAPE).strings[shape]
            : "UNAV");
      }
      break;
    }
    case MODE_PRESET_SAVE_CONFIRM:
      display_.Print(confirm_yes_ ? "YES " : "NO  ");
      break;

    case MODE_PRESET_SAVE_ERROR:
      display_.Print("FAIL");
      break;

    case MODE_PRESET_SAVE_BUSY:
      display_.Print("BUSY");
      break;

    case MODE_PRESET_SAVE_UNCERTAIN:
      display_.Print("UNC ");
      break;

    case MODE_PRESET_SAVE_SPI_FAULT:
      display_.Print(audio_save_transition.state() ==
          AudioSaveTransition::kFlashFault ||
          audio_save_transition.state() ==
          AudioSaveTransition::kFlashRecoveryRequested ? "FPEC" :
          (((system_clock.milliseconds() - display_epoch_) / 700) & 1
              ? "HOLD" : "SPIF"));
      break;

    case MODE_PRESET_CAROUSEL:
      if (carousel_index_ == 0) {
        display_.Print("PRST");
      } else {
        const char* const labels[] = {
          "    ", "SHAP", "SAVE", "PREF"
        };
        display_.Print(labels[carousel_index_]);
      }
      break;

    case MODE_PRESET_BROWSER:
    case MODE_PRESET_SAVE_SELECT:
      {
        const uint8_t slot = mode_ == MODE_PRESET_BROWSER
            ? browser_slot_ : save_target_slot_;
        if (slot >= snapshot_codec::kSlotCount) {
          display_.Print("ERR ");
          break;
        }
        snapshot_codec::Snapshot candidate;
        snapshot_reader::SlotResult result =
            snapshot_engine.InspectSlot(slot, &candidate);
        const uint32_t elapsed = system_clock.milliseconds() - display_epoch_;
        const uint8_t frame = mode_ == MODE_PRESET_BROWSER
            ? static_cast<uint8_t>((elapsed / 1000) % 2)
            : static_cast<uint8_t>((elapsed / 400) % 4);
        if (frame == 0 ||
            (mode_ == MODE_PRESET_SAVE_SELECT && frame == 1) ||
            (mode_ == MODE_PRESET_BROWSER &&
             result == snapshot_reader::kSlotEmpty)) {
          PrintSlot(slot, mode_ == MODE_PRESET_BROWSER &&
              snapshot_engine.has_selection() &&
              slot == snapshot_engine.active_slot() && snapshot_engine.dirty(),
              result == snapshot_reader::kSlotEmpty);
        } else if (result == snapshot_reader::kSlotReady) {
          display_.Print(
              settings.metadata(SETTING_OSCILLATOR_SHAPE)
                  .strings[candidate.shape]);
        } else {
          const char* status = "BAD ";
          if (result == snapshot_reader::kSlotEmpty) status = "EmPt";
          if (result == snapshot_reader::kSlotUnavailableShape) status = "UNAV";
          if (result == snapshot_reader::kSlotNoBank) {
            status = snapshot_engine.open_status() ==
                snapshot_reader::kOpenConflict ? "CNFL" : "NOBK";
          }
          display_.Print(status);
        }
      }
      break;

    case MODE_PRESET_SHAPE_EDIT:
      {
        uint8_t shape = snapshot_engine.has_active_snapshot()
            ? snapshot_engine.active_snapshot()->shape
            : settings.GetValue(SETTING_OSCILLATOR_SHAPE);
        display_.Print(IsShapePlayable(shape)
            ? settings.metadata(SETTING_OSCILLATOR_SHAPE).strings[shape]
            : "UNAV");
      }
      break;

    case MODE_PRESET_UNAVAILABLE:
      display_.Print("OFF ");
      break;

    case MODE_SPLASH:
      {
        char text[] = "    ";
        text[0] = '\x98' + (splash_frame_ & 0x7);
        display_.Print(text);
      }
      break;
    
    case MODE_EDIT:
      {
        uint8_t value = setting_ == SETTING_CURSUS_MODE ? cursus_mode : settings.GetValue(setting_);
        if (setting_ == SETTING_OSCILLATOR_SHAPE &&
            snapshot_engine.has_active_snapshot()) {
          value = snapshot_engine.active_snapshot()->shape;
        }
        if (setting_ == SETTING_OSCILLATOR_SHAPE &&
            settings.meta_modulation()) {
          value = meta_shape_;
        }
        if (setting_ == SETTING_OSCILLATOR_SHAPE &&
            !IsShapePlayable(value)) {
          display_.Print("UNAV");
        } else {
          display_.Print(settings.metadata(setting_).strings[value]);
        }
      }
      break;
      
    case MODE_MENU:
      {
        if (setting_ == SETTING_CV_TESTER) {
          char text[] = "    ";
          if (!blink_) {
            for (uint8_t i = 0; i < kDisplayWidth; ++i) {
              text[i] = '\x90' + (cv_[i] * 7 >> 12);
            }
          }
          display_.Print(text);
        } else if (setting_ == SETTING_MARQUEE) {
          uint8_t length = strlen(settings.marquee_text());
          uint8_t padded_length = length + 2 * kDisplayWidth - 4;
          uint8_t position = ((cv_[0] >> 4) * (padded_length - 1)) >> 8;
          position += (marquee_step_ % padded_length);
          position += 1;
          char text[] = "    ";
          for (uint8_t i = 0; i < kDisplayWidth; ++i) {
            uint8_t index = (position + i) % padded_length;
            if (index >= kDisplayWidth && index < kDisplayWidth + length) {
              text[i] = settings.marquee_text()[index - kDisplayWidth];
            }
          }
          display_.Print(text);
        } else {
          display_.Print(settings.metadata(setting_).name);
        }
      }
      break;
      
    case MODE_CALIBRATION_STEP_1:
      display_.Print(">C2 ");
      break;

    case MODE_CALIBRATION_STEP_2:
      display_.Print(">C4 ");
      break;

    case MODE_STORAGE_ERROR:
      display_.Print("FAIL");
      break;
      
    case MODE_MARQUEE_EDITOR:
      {
        char text[] = "    ";
        for (uint8_t i = 0; i < kDisplayWidth; ++i) {
          if ((marquee_character_ + i) >= kDisplayWidth - 1) {
            const char* marquee_text = settings.marquee_text();
            text[i] = marquee_text[marquee_character_ + i - kDisplayWidth + 1];
          }
        }
        display_.Print(text);
      }
      break;

    default:
      break;
  }
}

void Ui::OnLongClick() {
  switch (mode_) {
    case MODE_PRESET_SAVE_SPI_FAULT:
      if (audio_save_transition.RequestSpiRecovery() ||
          audio_save_transition.RequestFlashRecovery()) {
        mode_ = MODE_PRESET_SAVE_BUSY;
        FlushEvents();
      }
      break;

    case MODE_PRESET_SAVE_CONFIRM:
    case MODE_PRESET_SAVE_SELECT:
    case MODE_PRESET_SAVE_ERROR:
    case MODE_PRESET_SAVE_UNCERTAIN:
      mode_ = MODE_PRESET_CAROUSEL;
      carousel_index_ = 0;
      break;

    case MODE_PRESET_BROWSER:
      mode_ = MODE_PRESET_CAROUSEL;
      carousel_index_ = 0;
      break;

    case MODE_PRESET_SHAPE_EDIT:
      {
        int16_t timbre_adc;
        int16_t color_adc;
        ReadCvPair(&timbre_adc, &color_adc);
        if (!snapshot_engine.BeginTransient(timbre_adc, color_adc, settings)) {
          mode_ = MODE_PRESET_UNAVAILABLE;
          break;
        }
        SeedRandom();
        random_mode_ = 0;
        mode_ = MODE_PRESET_RANDOM;
      }
      break;

    case MODE_PRESET_RANDOM:
      mode_ = MODE_PRESET_SHAPE_EDIT;
      break;

    case MODE_PRESET_UNAVAILABLE:
      mode_ = MODE_PRESET_CAROUSEL;
      break;

    case MODE_PRESET_CAROUSEL:
      carousel_index_ = 0;
      break;

    case MODE_MARQUEE_EDITOR:
      mode_ = settings.Save() == Settings::kSaveOk
          ? MODE_MENU : MODE_STORAGE_ERROR;
      break;

    case MODE_MENU:
      if (setting_ == SETTING_CALIBRATION) {
        mode_ = MODE_CALIBRATION_STEP_1;
      } else if (setting_ == SETTING_MARQUEE) {
        mode_ = MODE_MARQUEE_EDITOR;
        marquee_character_ = 0;
        marquee_dirty_character_ = false;
        uint8_t length = strlen(settings.marquee_text());
        // Keep a terminator inside the 55-byte field, even when it is full.
        if (length < sizeof(settings.data().marquee_text) - 1) {
          settings.mutable_marquee_text()[length] = '\xA0';
          settings.mutable_marquee_text()[length + 1] = '\0';
        }
      } else if (setting_ == SETTING_VERSION) {
        if (settings.Reset() != Settings::kSaveOk) {
          mode_ = MODE_STORAGE_ERROR;
        }
      } else {
        mode_ = MODE_PRESET_CAROUSEL;
        carousel_index_ = 0;
      }
      break;
    
    default:
      break;
  }
}

void Ui::OnClick() {
  switch (mode_) {
    case MODE_PRESET_RANDOM:
      GenerateRandom();
      break;
    case MODE_PRESET_SAVE_CONFIRM:
      if (confirm_yes_) {
        ConfirmSave();
      } else {
        mode_ = MODE_PRESET_SAVE_SELECT;
      }
      break;

    case MODE_PRESET_SAVE_SELECT:
      confirm_yes_ = false;
      mode_ = MODE_PRESET_SAVE_CONFIRM;
      break;

    case MODE_PRESET_SAVE_ERROR:
    case MODE_PRESET_SAVE_UNCERTAIN:
      mode_ = MODE_PRESET_CAROUSEL;
      carousel_index_ = 0;
      break;

    case MODE_PRESET_CAROUSEL:
      if (carousel_index_ == 0) {
        browser_slot_ = 0;
        snapshot_codec::Snapshot candidate;
        if (snapshot_engine.has_selection() &&
            snapshot_engine.has_active_snapshot() &&
            !snapshot_engine.selected_empty() &&
            snapshot_engine.InspectSlot(snapshot_engine.active_slot(),
                                        &candidate) == snapshot_reader::kSlotReady) {
          browser_slot_ = snapshot_engine.active_slot();
        } else {
          for (uint8_t slot = 0; slot < snapshot_codec::kSlotCount; ++slot) {
            if (snapshot_engine.InspectSlot(slot, &candidate) ==
                snapshot_reader::kSlotReady) {
              browser_slot_ = slot;
              break;
            }
          }
        }
        mode_ = MODE_PRESET_BROWSER;
      } else if (carousel_index_ == 1) {
        mode_ = MODE_PRESET_SHAPE_EDIT;
      } else if (carousel_index_ == 3) {
        mode_ = MODE_MENU;
      } else if (carousel_index_ == 2) {
        save_target_slot_ = snapshot_engine.has_selection()
            ? snapshot_engine.active_slot() : 0;
        confirm_yes_ = false;
        mode_ = MODE_PRESET_SAVE_SELECT;
      }
      break;

    case MODE_PRESET_BROWSER:
      {
        if (browser_slot_ >= snapshot_codec::kSlotCount) break;
        int16_t timbre_adc;
        int16_t color_adc;
        ReadCvPair(&timbre_adc, &color_adc);
        const snapshot_reader::SlotResult result = snapshot_engine.LoadSlot(
            browser_slot_, timbre_adc, color_adc, settings);
        if (result == snapshot_reader::kSlotEmpty) {
          if (snapshot_engine.SelectEmptySlot(browser_slot_) ==
              snapshot_reader::kSlotEmpty) {
            display_epoch_ = system_clock.milliseconds();
          }
        } else if (result == snapshot_reader::kSlotReady) {
          display_epoch_ = system_clock.milliseconds();
        }
        // Stay in PRESET; only a long press leaves the browser.
      }
      break;

    case MODE_PRESET_SHAPE_EDIT:
    case MODE_PRESET_UNAVAILABLE:
      mode_ = MODE_PRESET_CAROUSEL;
      break;

    case MODE_STORAGE_ERROR:
      mode_ = MODE_MENU;
      break;

    case MODE_EDIT:
      mode_ = MODE_MENU;
      break;
      
    case MODE_MARQUEE_EDITOR:
      {
        if (marquee_character_ == 53) {
          ++marquee_character_;
          settings.mutable_marquee_text()[marquee_character_] = '\0';
        } else if (settings.marquee_text()[marquee_character_] == '\xA0') {
          settings.mutable_marquee_text()[marquee_character_] = '\0';
        } else {
          if (marquee_dirty_character_) {
            settings.mutable_marquee_text()[marquee_character_ + 1] = \
                settings.marquee_text()[marquee_character_];
            if (marquee_character_ < 52) {
              settings.mutable_marquee_text()[marquee_character_ + 2] = '\0';
            }
          }
          ++marquee_character_;
          marquee_dirty_character_ = false;
        }
        if (settings.marquee_text()[marquee_character_] == '\0') {
          mode_ = settings.Save() == Settings::kSaveOk
              ? MODE_MENU : MODE_STORAGE_ERROR;
        }
      }
      break;
      
    case MODE_MENU:
      if ((setting_ <= SETTING_LAST_EDITABLE_SETTING || setting_ == SETTING_CURSUS_MODE)) {
        mode_ = MODE_EDIT;
      } else if (setting_ == SETTING_VERSION) {
        mode_ = MODE_PRESET_CAROUSEL;
        carousel_index_ = 0;
      }
      break;
      
    case MODE_CALIBRATION_STEP_1:
      adc_code_c2_ = cv_[2];
      adc_code_min_[0] = cv_[0];
      adc_code_min_[1] = cv_[1];
      mode_ = MODE_CALIBRATION_STEP_2;
      break;
      
    case MODE_CALIBRATION_STEP_2:
      if (settings.Calibrate(
          adc_code_c2_,
          cv_[2],
          cv_[3],
          adc_code_min_[0],
          cv_[0],
          adc_code_min_[1],
          cv_[1]) != Settings::kSaveOk) {
        mode_ = MODE_STORAGE_ERROR;
      } else {
        mode_ = MODE_MENU;
      }
      break;
      
    default:
      break;
  }
}

void Ui::OnIncrement(const Event& e) {
  switch (mode_) {
    case MODE_PRESET_RANDOM:
      random_mode_ = WrapIndex(random_mode_, e.data, 2);
      break;
    case MODE_PRESET_SAVE_CONFIRM:
      if (e.data % 2 != 0) confirm_yes_ = !confirm_yes_;
      break;

    case MODE_PRESET_SAVE_SELECT:
      if (save_target_slot_ >= snapshot_codec::kSlotCount) {
        mode_ = MODE_PRESET_SAVE_ERROR;
      } else {
        save_target_slot_ = ClampSlot(save_target_slot_, e.data);
      }
      break;

    case MODE_PRESET_CAROUSEL:
      carousel_index_ = WrapIndex(carousel_index_, e.data, kCarouselCount);
      break;

    case MODE_PRESET_BROWSER:
      if (browser_slot_ >= snapshot_codec::kSlotCount) {
        mode_ = MODE_PRESET_UNAVAILABLE;
      } else {
        browser_slot_ = ClampSlot(browser_slot_, e.data);
      }
      break;

    case MODE_PRESET_SHAPE_EDIT:
      {
        uint8_t shape = snapshot_engine.has_active_snapshot()
            ? snapshot_engine.active_snapshot()->shape
            : settings.GetValue(SETTING_OSCILLATOR_SHAPE);
        shape = StepSelectableShape(shape, e.data);
        EditShape(shape);
      }
      break;

    case MODE_MARQUEE_EDITOR:
      {
        char c = settings.marquee_text()[marquee_character_];
        c += e.data;
        if (c <= ' ') {
          c = ' ';
        } else if (c >= '\xA0') {
          c = '\xA0';
        }
        settings.mutable_marquee_text()[marquee_character_] = c;
        marquee_dirty_character_ = true;
      }
      break;

    case MODE_EDIT:
      {
        int16_t value = setting_ == SETTING_CURSUS_MODE ? cursus_mode : settings.GetValue(setting_);
        if (setting_ == SETTING_OSCILLATOR_SHAPE &&
            snapshot_engine.has_active_snapshot()) {
          value = snapshot_engine.active_snapshot()->shape;
        }
        value = setting_ == SETTING_OSCILLATOR_SHAPE
            ? StepSelectableShape(value, e.data)
            : settings.metadata(setting_).Clip(value + e.data);
        if (setting_ == SETTING_OSCILLATOR_SHAPE &&
            (snapshot_engine.has_active_snapshot() ||
             snapshot_engine.selected_empty())) {
          EditShape(value);
        } else {
          if (setting_ == SETTING_CURSUS_MODE) cursus_mode = value;
          else settings.SetValue(setting_, value);
          if (setting_ == SETTING_TRIG_DELAY) {
            trigger_delay_for_audio_.Publish(static_cast<uint8_t>(value));
          }
        }
        display_.set_brightness(settings.GetValue(SETTING_BRIGHTNESS) + 1);
      }
      break;
      
    case MODE_MENU:
      {
        setting_index_ += e.data;
        if (setting_index_ < 0) {
          setting_index_ = 0;
        } else if (setting_index_ >= SETTING_MENU_COUNT) {
          setting_index_ = SETTING_MENU_COUNT - 1;
        }
        setting_ = settings.setting_at_index(setting_index_);
        marquee_step_ = 0;
      }
      break;
      
    default:
      break;
  }
}

void Ui::DoEvents() {
  if (mode_ == MODE_PRESET_SAVE_BUSY) {
    queue_.Flush();
    return;
  }
  bool refresh_display_ = false;
  while (queue_.available()) {
    Event e = queue_.PullEvent();
    display_epoch_ = system_clock.milliseconds();
    if (e.control_type == CONTROL_ENCODER_CLICK) {
      OnClick();
    } else if (e.control_type == CONTROL_ENCODER_LONG_CLICK) {
      OnLongClick();
    } else if (e.control_type == CONTROL_ENCODER) {
      OnIncrement(e);
    }
    refresh_display_ = true;
  }
  if (queue_.idle_time() > 1000) {
    refresh_display_ = true;
  }
  if (queue_.idle_time() >= 50 && mode_ == MODE_SPLASH) {
    ++splash_frame_;
    if (splash_frame_ == 8) {
      splash_frame_ = 0;
      mode_ = MODE_PRESET_CAROUSEL;
      carousel_index_ = 0;
      display_epoch_ = system_clock.milliseconds();
      setting_ = SETTING_OSCILLATOR_SHAPE;
    }
    refresh_display_ = true;
  }
  if (queue_.idle_time() >= 50 &&
      (setting_ == SETTING_CV_TESTER ||
      setting_ == SETTING_MARQUEE)) {
    refresh_display_ = true;
  }
  if (queue_.idle_time() >= 50 &&
      setting_ == SETTING_OSCILLATOR_SHAPE &&
      mode_ == MODE_EDIT &&
      settings.meta_modulation()) {
    refresh_display_ = true;
  }
  if (queue_.idle_time() >= 100 &&
      (mode_ == MODE_PRESET_CAROUSEL || mode_ == MODE_PRESET_BROWSER ||
       mode_ == MODE_PRESET_SAVE_SELECT ||
       mode_ == MODE_PRESET_SAVE_SPI_FAULT)) {
    refresh_display_ = true;
  }
  if (refresh_display_) {
    queue_.Touch();
    RefreshDisplay();
    blink_ = false;
  }
}

}  // namespace braids
