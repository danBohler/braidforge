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
// Macro-oscillator entry point.

#ifndef BRAIDS_MACRO_OSCILLATOR_H_
#define BRAIDS_MACRO_OSCILLATOR_H_

#include "stmlib/stmlib.h"

#include <cstring>

#include "braids/analog_oscillator.h"
#include "braids/digital_oscillator.h"
#include "braids/resources.h"
#include "braids/settings.h"
#include "braids/new_oscillators.h"
#include "braids/vintage_2xm.h"
#include "braids/string_q15.h"
#include "braids/basimilus_engine.h"
#include <new>
#include "tools/braids-arm/prototypes/ebmb_dsp.h"
#include "tools/braids-arm/prototypes/ebmb_sample_engine.h"

namespace braids {
  
class MacroOscillator {
 public:
  typedef void (MacroOscillator::*RenderFn)(const uint8_t*, int16_t*, size_t);

  MacroOscillator() : ebmb_(braids_prototype::kSolidEbm) { }
  ~MacroOscillator() { }
  
  inline void Init() {
    shape_ = MACRO_OSC_SHAPE_CSAW;
    pitch_ = 0;
    parameter_[0] = 0;
    parameter_[1] = 0;
    analog_oscillator_[0].Init();
    analog_oscillator_[1].Init();
    analog_oscillator_[2].Init();
    digital_oscillator_.Init();
    string_q15_.Init(digital_oscillator_.string_shared_delay());
    inhr_.Init();
    fmbs_.Init();
    vintage_2xm_.Init();
    ebmb_.Init();
    ebsm_.Init();
    basm_trigger_pending_ = false;
    lp_state_ = 0;
    previous_parameter_[0] = 0;
    previous_parameter_[1] = 0;
  }
  
  inline void set_shape(MacroOscillatorShape shape) {
    if (shape != shape_) {
      if (shape_ == MACRO_OSC_SHAPE_BASIMILUS) {
        Basm()->~BasimilusEngine();
        digital_oscillator_.Init();
      }
      if (shape_ == MACRO_OSC_SHAPE_PLK2)
        digital_oscillator_.invalidate_after_plk2();
      digital_oscillator_.Strike();
      if (shape == MACRO_OSC_SHAPE_PLK2)
        string_q15_.Init(digital_oscillator_.string_shared_delay());
      if (shape == MACRO_OSC_SHAPE_INHR) inhr_.Trigger();
      if (shape == MACRO_OSC_SHAPE_FMBS) fmbs_.Trigger();
      if (shape == MACRO_OSC_SHAPE_2XM) vintage_2xm_.Init();
      if (shape >= MACRO_OSC_SHAPE_EBSL &&
          shape <= MACRO_OSC_SHAPE_EBIN) {
        ebmb_.SetMode(static_cast<braids_prototype::EbmbMode>(
            shape - MACRO_OSC_SHAPE_EBSL));
        ebmb_.Init();
        ebmb_.Trigger();
      }
      if (shape == MACRO_OSC_SHAPE_EBSM) ebsm_.Trigger();
      if (shape == MACRO_OSC_SHAPE_BASIMILUS) {
        new (digital_oscillator_.string_shared_delay()) plaits::BasimilusEngine();
        Basm()->Init();
        basm_trigger_pending_ = true;
      }
    }
    shape_ = shape;
  }

  inline void set_pitch(int16_t pitch) {
    pitch_ = pitch;
  }

  inline int16_t pitch() const { return pitch_; }

#ifdef BRAIDS_PROFILE_07B5
  inline MacroOscillatorShape shape() const { return shape_; }
#endif

  inline void set_parameters(
      int16_t parameter_1,
      int16_t parameter_2) {
    parameter_[0] = parameter_1;
    parameter_[1] = parameter_2;
  }
  
  inline void Strike() {
    digital_oscillator_.Strike();
    if (shape_ == MACRO_OSC_SHAPE_INHR) inhr_.Trigger();
    if (shape_ == MACRO_OSC_SHAPE_FMBS) fmbs_.Trigger();
    if (shape_ >= MACRO_OSC_SHAPE_EBSL &&
        shape_ <= MACRO_OSC_SHAPE_EBIN) ebmb_.Trigger();
    if (shape_ == MACRO_OSC_SHAPE_EBSM) ebsm_.Trigger();
    if (shape_ == MACRO_OSC_SHAPE_BASIMILUS) basm_trigger_pending_ = true;
    if (shape_ == MACRO_OSC_SHAPE_PLK2)
      string_q15_.Trigger(digital_oscillator_.string_period_q8_for_pitch(pitch_));
  }
  
  // Reads no GPIO and changes no shared trigger policy; other shapes untouched.
  inline bool needs_basm_gate() const { return shape_ == MACRO_OSC_SHAPE_BASIMILUS; }
  inline void set_basm_gate(bool high) {
    if (shape_ == MACRO_OSC_SHAPE_BASIMILUS) Basm()->set_gate(high);
  }
  void Render(const uint8_t* sync_buffer, int16_t* buffer, size_t size);
  
 private:
  plaits::BasimilusEngine* Basm() {
    return reinterpret_cast<plaits::BasimilusEngine*>(digital_oscillator_.string_shared_delay());
  }
  bool basm_trigger_pending_;
  typedef char BasmArenaFits[(sizeof(plaits::BasimilusEngine) <= 8192) ? 1 : -1];
  void RenderCSaw(const uint8_t*, int16_t*, size_t);
  void RenderMorph(const uint8_t*, int16_t*, size_t);
  void RenderSawSquare(const uint8_t*, int16_t*, size_t);
  void RenderSub(const uint8_t*, int16_t*, size_t);
  void RenderDualSync(const uint8_t*, int16_t*, size_t);
  void RenderSineTriangle(const uint8_t*, int16_t*, size_t);
  void RenderBuzz(const uint8_t*, int16_t*, size_t);
  void RenderDigital(const uint8_t*, int16_t*, size_t);
  void RenderInhr(const uint8_t*, int16_t*, size_t);
  void RenderFmbs(const uint8_t*, int16_t*, size_t);
  void Render2xm(const uint8_t*, int16_t*, size_t);
  void RenderEbmb(const uint8_t*, int16_t*, size_t);
  void RenderEbsm(const uint8_t*, int16_t*, size_t);
  void RenderSawComb(const uint8_t*, int16_t*, size_t);
  void RenderTriple(const uint8_t*, int16_t*, size_t);
  void ConfigureTriple(AnalogOscillatorShape shape);

  int16_t parameter_[2];
  int16_t previous_parameter_[2];
  int16_t pitch_;
  uint8_t sync_buffer_[24];
  int16_t temp_buffer_[24];
  int32_t lp_state_;
  
  AnalogOscillator analog_oscillator_[3];
  DigitalOscillator digital_oscillator_;
  InhrDsp inhr_;
  FmbsDsp fmbs_;
  Vintage2xmDsp vintage_2xm_;
  braidforge_private::StringQ15 string_q15_;
  braids_prototype::EbmbDsp ebmb_;
  braids_sample_prototype::EbmbSampleEngine ebsm_;
  
  MacroOscillatorShape shape_;
  static RenderFn const fn_table_[];
  
  DISALLOW_COPY_AND_ASSIGN(MacroOscillator);
};

}  // namespace braids

#endif // BRAIDS_MACRO_OSCILLATOR_H_
