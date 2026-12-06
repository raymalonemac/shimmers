// Shimmers C API for the web build: one global Engine, shared I/O buffers.
#include "shimmers_core.h"
#include "shimmers_engine.h"

namespace {
shimmers::Engine engine;
float io_in[SHIMMERS_MAX_FRAMES];
float io_out_l[SHIMMERS_MAX_FRAMES];
float io_out_r[SHIMMERS_MAX_FRAMES];
}  // namespace

extern "C" {
void shimmers_init() { engine.Init(); }
float* shimmers_in_ptr() { return io_in; }
float* shimmers_out_l_ptr() { return io_out_l; }
float* shimmers_out_r_ptr() { return io_out_r; }
void shimmers_set(int param, float value) { engine.Set(param, value); }
void shimmers_note_on(float midi_note) { engine.NoteOn(midi_note); }
void shimmers_strum() { engine.Strum(); }
void shimmers_process(int frames) {
  if (frames > SHIMMERS_MAX_FRAMES) frames = SHIMMERS_MAX_FRAMES;
  engine.Process(io_in, io_out_l, io_out_r, static_cast<size_t>(frames));
}
}  // extern "C"
