// Shimmers audio worklet: runs the Rings DSP (WebAssembly) at 48 kHz.
class ShimmersProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const mod = new WebAssembly.Module(options.processorOptions.wasm);
    this.e = new WebAssembly.Instance(mod, {}).exports;
    if (this.e._initialize) this.e._initialize();
    this.e.shimmers_init();
    this.base = [0.5, 0.5, 0.5, 0.5, 0.5];   // structure, brightness, damping, position, frequency
    this.trim = [0, 0, 0, 0, 0];              // brightness, frequency(FM), damping, structure, position
    this.hz = 0.25; this.ph = 0; this.bend = 0;
    this.odd = true; this.even = true; this.vol = 0.8; this.gain = 1;
    this.blocks = 0;
    this.port.onmessage = (ev) => {
      const m = ev.data, e = this.e;
      if (m.t === 'k') this.base = m.base;
      else if (m.t === 'trim') this.trim = m.d;
      else if (m.t === 'lfo') this.hz = m.hz;
      else if (m.t === 'p') e.shimmers_set(m.id, m.v);
      else if (m.t === 'note') e.shimmers_note_on(m.n);
      else if (m.t === 'strum') e.shimmers_strum();
      else if (m.t === 'bend') this.bend = m.v;
      else if (m.t === 'out') { this.odd = m.odd; this.even = m.even; this.vol = m.vol; this.gain = m.gain; }
    };
  }
  process(inputs, outputs) {
    const e = this.e, out = outputs[0], n = out[0].length;
    this.ph += n / sampleRate * this.hz; if (this.ph > 1) this.ph -= 1;
    const lfo = Math.sin(this.ph * 2 * Math.PI), b = this.base, t = this.trim;
    const c = (v) => v < 0 ? 0 : v > 1 ? 1 : v;
    e.shimmers_set(0, c(b[0] + t[3] * lfo * 0.5));
    e.shimmers_set(1, c(b[1] + t[0] * lfo * 0.5));
    e.shimmers_set(2, c(b[2] + t[2] * lfo * 0.5));
    e.shimmers_set(3, c(b[3] + t[4] * lfo * 0.5));
    e.shimmers_set(4, b[4]);
    e.shimmers_set(5, t[1] * lfo * 12 + this.bend);
    const mem = new Float32Array(e.memory.buffer);
    const ip = e.shimmers_in_ptr() >> 2, lp = e.shimmers_out_l_ptr() >> 2, rp = e.shimmers_out_r_ptr() >> 2;
    const inp = inputs[0] && inputs[0][0];
    for (let i = 0; i < n; i++) mem[ip + i] = inp ? inp[i] * this.gain : 0;
    e.shimmers_process(n);
    const L = out[0], R = out[1] || out[0], v = this.vol;
    for (let i = 0; i < n; i++) {
      const o = mem[lp + i], ev = mem[rp + i];
      if (this.odd && this.even) { L[i] = o * v; R[i] = ev * v; }
      else if (this.odd || this.even) { const s = (o + ev) * 0.5 * v; L[i] = s; R[i] = s; }
      else { L[i] = 0; R[i] = 0; }
    }
    if ((++this.blocks & 7) === 0) this.port.postMessage({ lfo });
    return true;
  }
}
registerProcessor('shimmers', ShimmersProcessor);
