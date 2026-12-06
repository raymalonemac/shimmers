// Shimmers core: C API around the Rings DSP (MIT, Emilie Gillet).
#ifndef SHIMMERS_CORE_H_
#define SHIMMERS_CORE_H_

#define SHIMMERS_MAX_FRAMES 4096
#define SHIMMERS_SAMPLE_RATE 48000

enum {
  SHIMMERS_STRUCTURE = 0,
  SHIMMERS_BRIGHTNESS,
  SHIMMERS_DAMPING,
  SHIMMERS_POSITION,
  SHIMMERS_FREQUENCY,
  SHIMMERS_FM,
  SHIMMERS_MODEL,      // 0 modal, 1 sympathetic strings, 2 string, 3 FM voice,
                      // 4 quantized sympathetic strings, 5 string + reverb
  SHIMMERS_POLYPHONY,  // 1, 2 or 4
  SHIMMERS_EASTER,     // 1 = string synth mode
  SHIMMERS_FX,         // string synth FX 0..5
  SHIMMERS_AUDIO_IN,   // 1 = audio input excites the resonator
  SHIMMERS_NOTE_MODE   // 1 = pitch follows played notes
};

#ifdef __cplusplus
extern "C" {
#endif

void shimmers_init(void);
float* shimmers_in_ptr(void);
float* shimmers_out_l_ptr(void);
float* shimmers_out_r_ptr(void);
void shimmers_set(int param, float value);
void shimmers_note_on(float midi_note);
void shimmers_strum(void);
void shimmers_process(int frames);

#ifdef __cplusplus
}
#endif

#endif  // SHIMMERS_CORE_H_
