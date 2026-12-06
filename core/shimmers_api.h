// Opaque handle API for hosts (JUCE plugin) that should not see the
// Rings / stmlib headers and their macros.
#ifndef SHIMMERS_API_H_
#define SHIMMERS_API_H_

#include <cstddef>

namespace shimmers {

struct Handle;

Handle* Create();
void Destroy(Handle* h);
void Init(Handle* h);
void Set(Handle* h, int param, float value);
void NoteOn(Handle* h, float midi_note);
void Strum(Handle* h);
// Processes at 48 kHz. `in` may be null.
void Process(Handle* h, const float* in, float* out_l, float* out_r, size_t frames);

constexpr double kEngineRate = 48000.0;

enum Param {
  kStructure = 0, kBrightness, kDamping, kPosition, kFrequency, kFm,
  kModel, kPolyphony, kEaster, kFx, kAudioIn, kNoteMode
};

}  // namespace shimmers

#endif  // SHIMMERS_API_H_
