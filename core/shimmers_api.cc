#include "shimmers_api.h"
#include "shimmers_engine.h"

namespace shimmers {

struct Handle { Engine engine; };

Handle* Create() { return new Handle(); }
void Destroy(Handle* h) { delete h; }
void Init(Handle* h) { h->engine.Init(); }
void Set(Handle* h, int param, float value) { h->engine.Set(param, value); }
void NoteOn(Handle* h, float midi_note) { h->engine.NoteOn(midi_note); }
void Strum(Handle* h) { h->engine.Strum(); }
void Process(Handle* h, const float* in, float* out_l, float* out_r, size_t frames) {
  h->engine.Process(in, out_l, out_r, frames);
}

}  // namespace shimmers
