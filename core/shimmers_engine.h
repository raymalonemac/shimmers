// Shimmers engine: one self-contained instance of the Rings DSP
// (rings/dsp + stmlib, Copyright Emilie Gillet, MIT licence).
// Runs at 48 kHz in fixed 24-sample blocks; Process() adapts any block size.
#ifndef SHIMMERS_ENGINE_H_
#define SHIMMERS_ENGINE_H_

#include <cstddef>
#include <cstdint>

#include "shimmers_api.h"
#include "rings/dsp/part.h"
#include "rings/dsp/strummer.h"
#include "rings/dsp/string_synth_part.h"

namespace shimmers {


class Engine {
 public:
  static constexpr float kRate = 48000.0f;
  void Init();
  void Set(int param, float value);
  void NoteOn(float midi_note);
  void Strum() { strum_ = true; }
  // in may be null. Writes `frames` samples of odd (l) and even (r) output.
  void Process(const float* in, float* out_l, float* out_r, size_t frames);

 private:
  void RenderBlock();
  void ApplyModes();

  uint16_t reverb_buffer_[32768];
  rings::Part part_;
  rings::StringSynthPart string_synth_;
  rings::Strummer strummer_;

  float in_block_[rings::kMaxBlockSize];
  float out_block_[rings::kMaxBlockSize];
  float aux_block_[rings::kMaxBlockSize];
  float carry_l_[rings::kMaxBlockSize], carry_r_[rings::kMaxBlockSize];
  size_t carry_count_ = 0, carry_pos_ = 0;
  float pending_in_[rings::kMaxBlockSize];
  size_t pending_in_count_ = 0;

  float structure_ = 0.5f, brightness_ = 0.5f, damping_ = 0.5f, position_ = 0.5f;
  float frequency_ = 0.5f, fm_ = 0.0f;
  int model_ = 0, polyphony_ = 1, fx_ = 0;
  bool easter_ = false, audio_in_ = false, note_mode_ = false, strum_ = false;
  float note_ = 60.0f, in_level_ = 0.0f;
};

}  // namespace shimmers

#endif  // SHIMMERS_ENGINE_H_
