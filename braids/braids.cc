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

#include <stm32f10x_conf.h>

#include <algorithm>

#include "stmlib/utils/dsp.h"
#include "stmlib/utils/ring_buffer.h"
#include "stmlib/system/system_clock.h"
#include "stmlib/system/uid.h"

#include "braids/drivers/adc.h"
#include "braids/drivers/dac.h"
#include "braids/drivers/debug_pin.h"
#include "braids/drivers/gate_input.h"
#include "braids/drivers/internal_adc.h"
#include "braids/drivers/system.h"
#include "braids/audio_save_transition.h"
#include "braids/audio_runtime_sync.h"
#include "braids/pitch_auto_trigger.h"
#include "braids/macro_oscillator.h"
#include "braids/profile_07b5.h"
#include "braids/snapshot_engine.h"
#include "braids/stm32_flash_backend.h"
#include "braids/signature_waveshaper.h"
#include "braids/vco_jitter_source.h"
#include "braids/ui.h"

// #define PROFILE_RENDER 1

using namespace braids;
using namespace std;
using namespace stmlib;

namespace braids {
SnapshotEngine snapshot_engine;
}

const size_t kNumBlocks = 4;
const size_t kBlockSize = 24;
typedef char AudioRingSizeMustMatchTracker[
    kNumBlocks == AudioBlockTracker::kBlockCount ? 1 : -1];

MacroOscillator osc;
Adc adc;
Dac dac;
DebugPin debug_pin;
GateInput gate_input;
InternalAdc internal_adc;
SignatureWaveshaper ws;
System sys;
VcoJitterSource jitter_source;
Ui ui;

size_t current_sample;
int16_t audio_samples[kNumBlocks][kBlockSize];
uint8_t sync_samples[kNumBlocks][kBlockSize];
AudioBlockTracker audio_block_tracker;
AudioOutputGate empty_slot_output_gate;

TriggerEventLatch trigger_events;
TriggerEventLatch trigger_due_events;
PitchAutoTrigger pitch_auto_trigger;
uint16_t trigger_delay;
bool audio_timer_parked;

extern "C" {
  
void HardFault_Handler(void) { while (1); }
void MemManage_Handler(void) { while (1); }
void BusFault_Handler(void) { while (1); }
void UsageFault_Handler(void) { while (1); }
void NMI_Handler(void) { }
void SVC_Handler(void) { }
void DebugMon_Handler(void) { }
void PendSV_Handler(void) { }

}

extern "C" {

void SysTick_Handler() {
  ui.Poll();
}

void TIM1_UP_IRQHandler(void) {
  if (!(TIM1->SR & TIM_IT_Update)) {
    return;
  }
#ifdef BRAIDS_PROFILE_07B5
  const uint32_t profile_irq_start = profile_07b5::BeginIrq();
#endif
  TIM1->SR = (uint16_t)~TIM_IT_Update;
  
  if (current_sample == 0) audio_block_tracker.BeginPlaybackBlock();
  const uint8_t block = audio_block_tracker.playback_block();
  int16_t sample = audio_block_tracker.playback_ready()
      ? audio_samples[block][current_sample] : 0;
  if (audio_save_transition.busy()) {
    sample = audio_save_transition.ProcessSample(sample);
  }
  dac.Write(-sample + 32768);

  bool trigger_detected = gate_input.raised();
  // A block claimed by the renderer is invalid until publication. If playback
  // reaches it before rendering finishes, don't touch its sync input while the
  // renderer may be consuming that array; the whole missed audio block is
  // already being silenced.
  if (audio_block_tracker.playback_ready()) {
    sync_samples[block][current_sample] = trigger_detected;
  }
  if (trigger_detected) trigger_events.Post();
  
  current_sample = current_sample + 1;
  if (current_sample >= kBlockSize) {
    current_sample = 0;
    audio_block_tracker.AdvancePlaybackBlock();
  }
  
  bool adc_scan_cycle_complete = adc.PipelinedScan();
  if (adc_scan_cycle_complete) {
    ui.UpdateCv(adc.channel(0), adc.channel(1), adc.channel(2), adc.channel(3));
    if (trigger_events.ConsumeFromTim1()) {
      const uint8_t delay_setting = ui.audio_trigger_delay();
      trigger_delay = delay_setting
          ? (1 << delay_setting) : 0;
      ++trigger_delay;
    }
    if (trigger_delay) {
      --trigger_delay;
      if (trigger_delay == 0) {
        trigger_due_events.Post();
      }
    }
  }
#ifdef BRAIDS_PROFILE_07B5
  profile_07b5::EndIrq(profile_irq_start);
#endif
}

}

void Init() {
  sys.Init(F_CPU / 96000 - 1, true);
  settings.Init();
  ui.Init();
  system_clock.Init();
  if (!settings.has_configuration()) {
    // Keep the audio interrupt disabled when calibration cannot be recovered.
    // SysTick alone refreshes the explicit error on the display.
    ui.Print("ERR ");
    SysTick_Config(F_CPU / 1000);
    while (1) { }
  }
  // Validate snapshot banks once before audio starts; do not select a slot.
  snapshot_engine.OpenFlash();
  adc.Init(false);
  gate_input.Init();
#ifdef PROFILE_RENDER
  debug_pin.Init();
#endif
  dac.Init();
  osc.Init();
  internal_adc.Init();
  
  for (size_t i = 0; i < kNumBlocks; ++i) {
    fill(&audio_samples[i][0], &audio_samples[i][kBlockSize], 0);
    fill(&sync_samples[i][0], &sync_samples[i][kBlockSize], 0);
  }
  current_sample = 0;
  audio_timer_parked = false;
  audio_block_tracker.Initialize();
  pitch_auto_trigger.Reset();
  
  ws.Init(GetUniqueId(1));
  jitter_source.Init();
#ifdef BRAIDS_PROFILE_07B5
  profile_07b5::Initialize();
#endif
  sys.StartTimers();
}

const uint16_t bit_reduction_masks[] = {
    0xc000,
    0xe000,
    0xf000,
    0xf800,
    0xff00,
    0xfff0,
    0xffff };

const uint16_t decimation_factors[] = { 24, 12, 6, 4, 3, 2, 1 };

void RenderBlock(uint8_t block) {
#ifdef BRAIDS_PROFILE_07B5
  const uint32_t profile_start = profile_07b5::BeginBlock();
#endif
  static int16_t previous_pitch = 0;
  static int16_t previous_shape = 0;
  static uint8_t previous_auto_shape = 0xff;
  static uint16_t gain_lp;

#ifdef PROFILE_RENDER
  debug_pin.High();
#endif
  if (ui.paques()) {
    osc.set_shape(MACRO_OSC_SHAPE_QUESTION_MARK);
  } else if (settings.meta_modulation() &&
             IsShapePlayable(snapshot_engine.shape_or(settings.shape())) &&
             snapshot_engine.shape_or(settings.shape()) <
                 MACRO_OSC_SHAPE_INHR) {
    int16_t shape = adc.channel(3);
    shape -= settings.data().fm_cv_offset;
    if (shape > previous_shape + 2 || shape < previous_shape - 2) {
      previous_shape = shape;
    } else {
      shape = previous_shape;
    }
    // Keep the original META CV mapping when new manual SHAPES are appended.
    shape = (MACRO_OSC_SHAPE_QUESTION_MARK + 1) * shape >> 11;
    shape += snapshot_engine.shape_or(settings.shape());
    if (shape >= MACRO_OSC_SHAPE_LAST_ACCESSIBLE_FROM_META) {
      shape = MACRO_OSC_SHAPE_LAST_ACCESSIBLE_FROM_META;
    } else if (shape <= 0) {
      shape = 0;
    }
    // META CV may land on a removed ID; choose an available neighbour.
    while (shape < MACRO_OSC_SHAPE_LAST_ACCESSIBLE_FROM_META &&
           !IsShapeSelectable(static_cast<uint8_t>(shape))) ++shape;
    while (!IsShapeSelectable(static_cast<uint8_t>(shape))) --shape;
    MacroOscillatorShape osc_shape = static_cast<MacroOscillatorShape>(shape);
    osc.set_shape(osc_shape);
    ui.set_meta_shape(osc_shape);
  } else {
    osc.set_shape(snapshot_engine.shape_or(settings.shape()));
  }
  
  // Apply the virtual snapshot base plus calibrated ADC movement since load.
  uint16_t parameters[2];
  for (uint16_t i = 0; i < 2; ++i) {
    parameters[i] = snapshot_engine.Parameter(i, adc.channel(i), settings);
  }
  osc.set_parameters(parameters[0], parameters[1]);
  
  // Apply hysteresis to ADC reading to prevent a single bit error to move
  // the quantized pitch up and down the quantization boundary.
  int32_t pitch = settings.adc_to_pitch(adc.channel(2));
  const int32_t voct_pitch = pitch;
  if (!settings.meta_modulation()) {
    pitch += settings.adc_to_fm(adc.channel(3));
  }
  const uint8_t active_shape = snapshot_engine.shape_or(settings.shape());
  const bool pitch_auto_shape = !ui.paques() &&
      (active_shape == MACRO_OSC_SHAPE_PLK2 ||
       active_shape == MACRO_OSC_SHAPE_STRUCK_BELL);
  if (!pitch_auto_shape || !settings.data().auto_trig ||
      active_shape != previous_auto_shape) {
    pitch_auto_trigger.Reset();
  }
  previous_auto_shape = active_shape;
  // Keep the original AUTO policy for every shape except PLK2 and BELL.
  int32_t pitch_delta = pitch - previous_pitch;
  if (!pitch_auto_shape && settings.data().auto_trig &&
      (pitch_delta >= 0x40 || -pitch_delta >= 0x40)) {
    trigger_events.Post();
  }
  previous_pitch = pitch;
  
  pitch += jitter_source.Render(settings.vco_drift());
  pitch += internal_adc.value() >> 8;
  
  if (pitch > 16383) {
    pitch = 16383;
  } else if (pitch < 0) {
    pitch = 0;
  }
  
  if (settings.vco_flatten()) {
    pitch = Interpolate88(lut_vco_detune, pitch << 2);
  }
  osc.set_pitch(pitch + settings.pitch_transposition());

  const bool trigger_due = trigger_due_events.ConsumeFromMain();
  if (trigger_due) {
    if (pitch_auto_shape) pitch_auto_trigger.ExternalTrigger(voct_pitch);
    osc.Strike();
    ui.StepMarquee();
  } else if (pitch_auto_shape && settings.data().auto_trig &&
             // A few ADC counts of V/OCT noise can prevent either pitched
             // model from recognizing a held note after a change.
             pitch_auto_trigger.Update(voct_pitch, 24)) {
    osc.Strike();
    ui.StepMarquee();
  }
  
  uint8_t* sync_buffer = sync_samples[block];
  int16_t* render_buffer = audio_samples[block];
  
#ifdef BRAIDS_PROFILE_07B5
  const uint32_t profile_dsp_start = profile_07b5::BeginDsp();
#endif
  osc.Render(sync_buffer, render_buffer, kBlockSize);
#ifdef BRAIDS_PROFILE_07B5
  profile_07b5::EndDsp(profile_dsp_start, static_cast<uint8_t>(osc.shape()));
#endif
  
  // Copy to DAC buffer with sample rate and bit reduction applied.
  int16_t held_sample = 0;
  uint8_t decimation_factor =
      decimation_factors[settings.data().sample_rate];
  uint16_t bit_mask = bit_reduction_masks[settings.data().resolution];
  const int32_t gain = 65535;
  uint16_t signature = settings.signature() * settings.signature() * 4095;
  uint8_t decimation_phase = 0;
  const bool empty_slot_muted = snapshot_engine.audio_muted();
  for (size_t i = 0; i < kBlockSize; ++i) {
    if (decimation_phase == 0) {
      held_sample = render_buffer[i] & bit_mask;
    }
    if (++decimation_phase == decimation_factor) decimation_phase = 0;
    int16_t sample = held_sample * gain_lp >> 16;
    gain_lp += (gain - gain_lp) >> 4;
    int16_t warped = ws.Transform(sample);
    render_buffer[i] = empty_slot_output_gate.Process(
        Mix(sample, warped, signature), empty_slot_muted);
  }
#ifdef PROFILE_RENDER
  debug_pin.Low();
#endif
#ifdef BRAIDS_PROFILE_07B5
  profile_07b5::EndBlock(profile_start, static_cast<uint8_t>(osc.shape()));
#endif
}

struct DacSpiBusy {
  bool operator()() const {
    const uint16_t status = SPI2->SR;
    return (status & SPI_SR_BSY) || !(status & SPI_SR_TXE);
  }
};

// The two values are captured before masking interrupts. A stuck FLASH BUSY
// leaves both maskable IRQs and the DAC timer parked until the controller is
// idle; recovery then requires a deliberate long press.
uint32_t saved_primask;
uint32_t saved_systick_ctrl;
bool flash_interrupts_paused;

void ResumeInterruptsAfterFlash() {
  if (!flash_interrupts_paused) return;
  SysTick->VAL = 0;
  SysTick->CTRL = saved_systick_ctrl;
  flash_interrupts_paused = false;
  __asm__ volatile ("" ::: "memory");
  if ((saved_primask & 1) == 0) __enable_irq();
}

void ServiceAudioSaveTransition() {
#ifndef APPLICATION
  static uint32_t simulated_clock;
#endif
  switch (audio_save_transition.state()) {
    case AudioSaveTransition::kCapture:
      audio_save_transition.BeginFadeOut();
      break;

    case AudioSaveTransition::kParkRequested:
      // The last TIM1 sample was already the DAC midpoint. Keep SysTick
      // running for the offline timing simulation and OLED refresh.
      TIM_ITConfig(TIM1, TIM_IT_Update, DISABLE);
      TIM_Cmd(TIM1, DISABLE);
      audio_timer_parked = true;
      TIM1->SR = static_cast<uint16_t>(~TIM_IT_Update);
      NVIC_ClearPendingIRQ(TIM1_UP_IRQn);
      // ProcessSample already sent the DAC midpoint on the last TIM1 update.
      // Do not start a second SPI transfer while that one may still be busy.
      {
        DacSpiBusy is_busy;
        if (!AudioSaveTransition::WaitForSpiIdle(is_busy, 1000)) {
          audio_save_transition.LatchSpiFault();
          ui.ShowSpiFault();
          break;
        }
      }
      audio_save_transition.MarkParked();
      if (!audio_save_transition.parked()) {
        audio_save_transition.Abort();
        break;
      }
      audio_save_transition.BeginPhysicalStorage();
      break;

    case AudioSaveTransition::kStoragePhysical:
      {
        saved_primask = __get_PRIMASK();
        __disable_irq();
        __asm__ volatile ("" ::: "memory");
        saved_systick_ctrl = SysTick->CTRL;
        SysTick->CTRL = 0;
        flash_interrupts_paused = true;

        stm32_flash_backend::FpecController controller;
        stm32_flash_backend::SnapshotBackend backend(controller);
        SnapshotSaveResult result = snapshot_engine.SaveCapturedSlot(
            &backend, audio_save_transition.slot(),
            audio_save_transition.captured(),
            audio_save_transition.timbre_adc(),
            audio_save_transition.color_adc(), settings);
        if (!stm32_flash_backend::LockControllerIfIdle()) {
          audio_save_transition.LatchFlashFault();
          break;
        }
        ResumeInterruptsAfterFlash();
        audio_save_transition.FinishPhysical(
            result == kSnapshotSaveOk
                ? AudioSaveTransition::kSimulatedOk
                : result == kSnapshotSaveUncertain
                    ? AudioSaveTransition::kSimulatedUncertain
                    : AudioSaveTransition::kSimulatedStorageError);
      }
      break;

    case AudioSaveTransition::kFlashFault:
      if (stm32_flash_backend::LockControllerIfIdle() &&
          flash_interrupts_paused) {
        ResumeInterruptsAfterFlash();
        ui.ShowFlashFault();
      }
      break;

    case AudioSaveTransition::kFlashRecoveryRequested:
      if (!stm32_flash_backend::LockControllerIfIdle()) {
        audio_save_transition.LatchFlashFault();
        ui.ShowFlashFault();
        break;
      }
      {
        DacSpiBusy is_busy;
        if (!audio_timer_parked ||
            !AudioSaveTransition::WaitForSpiIdle(is_busy, 1000)) {
          audio_save_transition.LatchSpiFault();
          ui.ShowSpiFault();
          break;
        }
        dac.Write(32768);
        if (!AudioSaveTransition::WaitForSpiIdle(is_busy, 1000)) {
          audio_save_transition.LatchSpiFault();
          ui.ShowSpiFault();
          break;
        }
        audio_save_transition.ConfirmFlashRecovery();
      }
      break;

    case AudioSaveTransition::kSpiRecoveryRequested:
      {
        DacSpiBusy is_busy;
        if (!audio_timer_parked ||
            !AudioSaveTransition::WaitForSpiIdle(is_busy, 1000)) {
          audio_save_transition.LatchSpiFault();
          ui.ShowSpiFault();
          break;
        }
        // Retry only after SPI is idle. A second bounded check must confirm
        // completion before the audio timer may be resumed.
        dac.Write(32768);
        if (!AudioSaveTransition::WaitForSpiIdle(is_busy, 1000)) {
          audio_save_transition.LatchSpiFault();
          ui.ShowSpiFault();
          break;
        }
        audio_save_transition.ConfirmSpiRecovery();
      }
      break;

#ifndef APPLICATION
    case AudioSaveTransition::kStorageSimulated:
      {
        // Time is supplied by the simulation runner, not used inside the
        // transition or as a FLASH timeout. Physical FLASH is disconnected.
        uint32_t now = system_clock.milliseconds();
        uint32_t elapsed = now - simulated_clock;
        if (elapsed) {
          simulated_clock = now;
          audio_save_transition.AdvanceSimulated(
              elapsed > 65535 ? 65535 : static_cast<uint16_t>(elapsed));
        }
      }
      break;

    case AudioSaveTransition::kVerifySimulated:
      // No persistent operation occurred. The interface must report failure.
      audio_save_transition.FinishSimulated(
          AudioSaveTransition::kSimulatedNotPersistent);
      break;
#endif

    case AudioSaveTransition::kFadeIn:
      // Every error path that reached the parked state resumes here.
      if (!audio_timer_parked) break;
      for (size_t i = 0; i < kNumBlocks; ++i) {
        fill(&audio_samples[i][0], &audio_samples[i][kBlockSize], 0);
        fill(&sync_samples[i][0], &sync_samples[i][kBlockSize], 0);
      }
      current_sample = 0;
      trigger_events.ClearWhileTim1Parked();
      trigger_due_events.ClearWhileTim1Parked();
      trigger_delay = 0;
      gate_input.raised();  // Discard edges missed while TIM1 was stopped.
      // Fill the two blocks ahead of playback before releasing TIM1. If the
      // fade starts against empty buffers, it can finish before audio arrives.
      audio_block_tracker.ReprimeForRestart();
      {
        uint8_t block;
        while (audio_block_tracker.BeginRender(&block)) {
          RenderBlock(block);
          audio_block_tracker.CompleteRender();
        }
      }
      audio_block_tracker.StartAtEarliestPreparedBlock();
      TIM1->SR = static_cast<uint16_t>(~TIM_IT_Update);
      NVIC_ClearPendingIRQ(TIM1_UP_IRQn);
      TIM_Cmd(TIM1, ENABLE);
      TIM_ITConfig(TIM1, TIM_IT_Update, ENABLE);
      audio_timer_parked = false;
      break;

    case AudioSaveTransition::kComplete:
    case AudioSaveTransition::kError:
    case AudioSaveTransition::kUncertain:
      ui.FinishSave(
          audio_save_transition.state() == AudioSaveTransition::kComplete,
          audio_save_transition.state() == AudioSaveTransition::kUncertain);
      audio_save_transition.Reset();
      break;

    default:
      break;
  }
}

int main(void) {
  Init();
  while (1) {
#ifdef BRAIDS_PROFILE_07B5
    profile_07b5::Background(system_clock.milliseconds(),
                            audio_block_tracker.underrun_count());
#endif
    ServiceAudioSaveTransition();
    if (!audio_timer_parked) {
      uint8_t block;
      if (audio_block_tracker.BeginRender(&block)) {
        RenderBlock(block);
        audio_block_tracker.CompleteRender();
      }
    }
    ui.DoEvents();
  }
}

#ifdef BRAIDS_PROFILE_07B5
#include "tools/braids-arm/profile_07b5.inc"
#endif
