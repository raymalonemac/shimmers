// Shimmers engine: wraps the Rings DSP (MIT, Emilie Gillet).
#include "shimmers_engine.h"

#include <cstring>

#include "rings/dsp/patch.h"
#include "rings/dsp/performance_state.h"

using namespace rings;

namespace shimmers {

void Engine::Init() {
  std::memset(reverb_buffer_, 0, sizeof(reverb_buffer_));
  strummer_.Init(0.01f, kSampleRate / kMaxBlockSize);
  part_.Init(reverb_buffer_);
  string_synth_.Init(reverb_buffer_);
  carry_count_ = carry_pos_ = pending_in_count_ = 0;
  in_level_ = 0.0f;
  ApplyModes();
}

void Engine::ApplyModes() {
  part_.set_polyphony(polyphony_);
  string_synth_.set_polyphony(polyphony_);
  part_.set_model(static_cast<ResonatorModel>(model_));
  string_synth_.set_fx(static_cast<FxType>(fx_));
}

void Engine::Set(int param, float value) {
  switch (param) {
    case kStructure: structure_ = value; break;
    case kBrightness: brightness_ = value; break;
    case kDamping: damping_ = value; break;
    case kPosition: position_ = value; break;
    case kFrequency: frequency_ = value; break;
    case kFm: fm_ = value; break;
    case kModel: {
      int m = static_cast<int>(value);
      if (m < 0) m = 0;
      if (m > 5) m = 5;
      if (m != model_) { model_ = m; ApplyModes(); }
      break;
    }
    case kPolyphony: {
      int p = static_cast<int>(value);
      p = p >= 4 ? 4 : p >= 2 ? 2 : 1;
      if (p != polyphony_) { polyphony_ = p; ApplyModes(); }
      break;
    }
    case kEaster: easter_ = value > 0.5f; break;
    case kFx: {
      int f = static_cast<int>(value);
      if (f < 0) f = 0;
      if (f > 5) f = 5;
      if (f != fx_) { fx_ = f; ApplyModes(); }
      break;
    }
    case kAudioIn: audio_in_ = value > 0.5f; break;
    case kNoteMode: note_mode_ = value > 0.5f; break;
  }
}

void Engine::NoteOn(float midi_note) {
  note_ = midi_note;
  note_mode_ = true;
  strum_ = true;
}

void Engine::RenderBlock() {
  PerformanceState ps;
  Patch patch;
  patch.structure = structure_ * 0.9995f;
  patch.brightness = brightness_;
  patch.damping = damping_;
  patch.position = position_;

  float transpose = 60.0f * frequency_;
  ps.internal_exciter = !audio_in_;
  ps.internal_note = !note_mode_;
  ps.fm = fm_;
  if (note_mode_) {
    // Played note sets the pitch; FREQUENCY transposes it by +/-30 semitones.
    int32_t t = static_cast<int32_t>(transpose + 0.5f);
    ps.tonic = 12.0f + t;
    ps.note = note_ - 42.0f;
  } else {
    ps.tonic = 12.0f + transpose;
    ps.note = 0.0f;
  }
  int32_t chord = static_cast<int32_t>(structure_ * (kNumChords - 1) + 0.5f);
  ps.chord = chord < 0 ? 0 : chord > kNumChords - 1 ? kNumChords - 1 : chord;

  if (strum_) {
    ps.internal_strum = false;
    ps.strum = true;
    strum_ = false;
  } else {
    // With audio in, the onset detector strums by itself.
    ps.internal_strum = audio_in_;
    ps.strum = false;
  }

  if (easter_) {
    strummer_.Process(NULL, kMaxBlockSize, &ps);
    string_synth_.Process(ps, patch, in_block_, out_block_, aux_block_, kMaxBlockSize);
  } else {
    const float kNoiseGateThreshold = 0.00003f;
    for (size_t i = 0; i < kMaxBlockSize; ++i) {
      float x = in_block_[i];
      float error = x * x - in_level_;
      in_level_ += error * (error > 0.0f ? 0.1f : 0.0001f);
      float gain = in_level_ <= kNoiseGateThreshold
          ? (1.0f / kNoiseGateThreshold) * in_level_ : 1.0f;
      in_block_[i] = gain * x;
    }
    strummer_.Process(in_block_, kMaxBlockSize, &ps);
    part_.Process(ps, patch, in_block_, out_block_, aux_block_, kMaxBlockSize);
  }
}

void Engine::Process(const float* in, float* out_l, float* out_r, size_t frames) {
  size_t written = 0, read = 0;
  while (written < frames) {
    if (carry_pos_ < carry_count_) {
      out_l[written] = carry_l_[carry_pos_];
      out_r[written] = carry_r_[carry_pos_];
      ++carry_pos_; ++written;
      continue;
    }
    while (pending_in_count_ < kMaxBlockSize && read < frames) {
      pending_in_[pending_in_count_++] = in ? in[read] : 0.0f;
      ++read;
    }
    for (size_t i = 0; i < kMaxBlockSize; ++i) {
      in_block_[i] = i < pending_in_count_ ? pending_in_[i] : 0.0f;
    }
    pending_in_count_ = 0;
    RenderBlock();
    std::memcpy(carry_l_, out_block_, sizeof(carry_l_));
    std::memcpy(carry_r_, aux_block_, sizeof(carry_r_));
    carry_count_ = kMaxBlockSize;
    carry_pos_ = 0;
  }
}

}  // namespace shimmers
