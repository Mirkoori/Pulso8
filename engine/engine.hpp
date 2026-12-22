// PULSO-8 - motore audio. Nessuna dipendenza: compila per WASM, test nativi e (in futuro) JUCE.
#pragma once

namespace p8 {

enum Param {
  VCO1_FREQ, VCO2_FREQ, VCO1_WAVE, VCO2_WAVE, VCO1_EG, VCO2_EG, VCO_DECAY, SYNC, FM,
  SEQ_MODE,              // 0 = VCO 1+2, 1 = off, 2 = solo VCO 2
  VCO1_LVL, VCO2_LVL, NOISE_LVL,
  CUTOFF, RESO, VCF_HP, VCF_DECAY, VCF_EG, NOISE_MOD,
  VCA_DECAY, VCA_SLOW, VOLUME, TEMPO,
  NUM_PARAMS
};

// patchbay: segnali in volt
enum In  { I_TRIG, I_VCA_CV, I_VEL, I_VCA_DEC, I_EXT, I_VCF_DEC, I_NOISE_LVL, I_VCO_DEC, I_VCF_MOD,
           I_VCO1_CV, I_FM, I_VCO2_CV, I_TEMPO, I_RUN, I_CLOCK, NUM_IN };
enum Out { O_VCA, O_VCA_EG, O_VCF_EG, O_VCO_EG, O_VCO1, O_VCO2, O_TRIG, O_VEL, O_PITCH, NUM_OUT };

// ---- matematica senza libm ----
inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float exp2a(float x) {
  x = clampf(x, -60.f, 60.f);
  int i = (int)x; if (x < i) --i;
  float f = x - i;
  float p = 1.f + f*(0.69314718f + f*(0.24022651f + f*(0.05550411f + f*(0.00961813f + f*(0.00133336f + f*0.00015403f)))));
  union { float f; int i; } u; u.i = (i + 127) << 23;
  return u.f * p;
}
inline float tanha(float x) { x = clampf(x, -3.f, 3.f); float s = x*x; return x*(27.f+s)/(27.f+9.f*s); }
inline float sina(float x) { // x in [-pi, pi]
  const float pi = 3.14159265f;
  if (x > pi/2) x = pi - x; else if (x < -pi/2) x = -pi - x;
  float s = x*x;
  return x*(1.f + s*(-0.16666667f + s*(0.00833333f + s*(-0.00019841f + s*0.0000027557f))));
}
inline float cosa(float x) { // x in [0, pi]
  return sina(1.57079633f - x);
}

struct Osc {
  float ph = 0.f, held = 0.f;   // held: campione in ritardo di 1 per il polyBLEP
  float corr = 0.f;
  static float wave(float p, bool square) {
    if (square) return p < 0.5f ? 1.f : -1.f;
    return p < 0.5f ? 4.f*p - 1.f : 3.f - 4.f*p;
  }
  // gradino di ampiezza h avvenuto 'd' campioni fa (0..1)
  void step(float h, float d, float& prev, float& now) {
    prev += h * 0.5f*d*d;
    now  -= h * 0.5f*(1.f-d)*(1.f-d);
  }
  // inc >= 0 o < 0 (FM lineare). syncD >= 0: reset dal master
  float tick(float inc, bool square, float syncD, float& wrapD) {
    wrapD = -1.f;
    float now = corr, prev = held;
    corr = 0.f;
    float old = ph;
    ph += inc;
    if (square && inc > 0.f) {
      if (old < 0.5f && ph >= 0.5f) step(-2.f, (ph-0.5f)/inc, prev, now);
    }
    if (ph >= 1.f) {
      ph -= 1.f;
      if (inc > 0.f) { wrapD = clampf(ph/inc, 0.f, 1.f); if (square) step(2.f, wrapD, prev, now); }
    } else if (ph < 0.f) ph += 1.f;
    if (syncD >= 0.f) {
      float target = clampf(syncD*inc, 0.f, 0.999f);
      float before = ph - target; if (before < 0.f) before += 1.f;
      float h = wave(0.f, square) - wave(before, square);
      ph = target;
      step(h, syncD, prev, now);
    }
    held = now + wave(ph, square);
    return prev;
  }
};

struct Ladder {          // 4 poli a ritardo zero, saturazione nell'anello
  float s[4] = {0,0,0,0};
  float tick(float in, float g, float k, bool hp) {
    float G = g/(1.f+g), b = 1.f/(1.f+g);
    float S = b*(G*G*G*s[0] + G*G*s[1] + G*s[2] + s[3]);
    float G4 = G*G*G*G;
    float drive = in * (hp ? 1.f : 1.f + 0.35f*k);
    float u = tanha((drive - k*S) / (1.f + k*G4));
    float y[4], x = u;
    for (int i = 0; i < 4; ++i) {
      float v = (x - s[i])*G;
      y[i] = v + s[i];
      s[i] = y[i] + v;
      x = y[i];
    }
    if (hp) return u - 4.f*y[0] + 6.f*y[1] - 4.f*y[2] + y[3];
    return y[3];
  }
};

struct Env {
  float v = 0.f, peak = 0.f; bool att = false;
  void trig(float p) { peak = p; att = true; }
  float tick(float attInc, float decCoef) {
    if (att) {
      if (v < peak) { v += attInc; if (v >= peak) { v = peak; att = false; } }
      else { v = peak; att = false; }
    } else v = v*decCoef + 1e-20f;
    return v;
  }
};

class Engine {
public:
  static constexpr int OS = 4, TAPS = 96;
  float p[NUM_PARAMS] = {};
  float pitch[8] = {};                       // ottave, -5..+5
  float vel[8] = {1,1,1,1,1,1,1,1};          // 0..1

  void init(float sampleRate) {
    sr = sampleRate; osr = sr*OS;
    // FIR di decimazione: sinc finestrata (Blackman), taglio 0.45*sr
    float sum = 0.f, fc = 0.45f/OS; const float pi = 3.14159265f, tau = 6.2831853f;
    for (int i = 0; i < TAPS; ++i) {
      float n = i - (TAPS-1)*0.5f;
      float ph = tau*fc*n; while (ph > pi) ph -= tau; while (ph < -pi) ph += tau;
      float sinc = sina(ph)/(pi*n);
      float a = tau*i/(TAPS-1); float c1 = a > pi ? tau - a : a;
      float a2 = 2*a; while (a2 > tau) a2 -= tau; float c2 = a2 > pi ? tau - a2 : a2;
      h[i] = sinc*(0.42f - 0.5f*cosa(c1) + 0.08f*cosa(c2));
      sum += h[i];
    }
    for (int i = 0; i < TAPS; ++i) h[i] /= sum;
    first = true;
  }
  void patch(int in, int out) {
    if (in < 0 || in >= NUM_IN) return;
    src[in] = out >= 0 && out < NUM_OUT ? out : -1;
    if (src[in] < 0) gate[in] = false;
  }
  void set(int id, float v) { if (id >= 0 && id < NUM_PARAMS) p[id] = v; }
  void setStep(int i, float pi_, float ve) { if (i >= 0 && i < 8) { pitch[i] = pi_; vel[i] = ve; } }
  int  step() const { return pos; }
  bool running() const { return run; }
  void setRun(bool r) { if (r && !run) { clock = 1.f; } run = r; }
  void advance() { pos = (pos+1) & 7; }
  void rewind() { pos = 7; clock = 1.f; }
  // chiamata appena prima di ogni passo da clock (usata dalle scene)
  void (*onStep)(void*, int) = nullptr;
  void* onStepData = nullptr;
  // pulsanti del pannello: attivi solo a sequencer fermo
  void buttonTrigger() { if (!run) trigger(); }
  void buttonAdvance() { if (!run) advance(); }
  // passo da clock: l'inviluppo parte solo se TRIGGER non ha un cavo (collegamento normalizzato)
  // sync con la DAW: l'host decide quando e quale step suonare
  void setHostSync(bool on) { hostSync = on; }
  void hostStep(int i) { if (src[I_CLOCK] >= 0) return; if (onStep) onStep(onStepData, i & 7); pos = i & 7; if (src[I_TRIG] < 0) trigger(); }
  void clockStep() { if (onStep) onStep(onStepData, (pos+1) & 7); advance(); if (src[I_TRIG] < 0) trigger(); }
  void trigger() {
    float v = src[I_VEL] >= 0 ? clampf(cv(I_VEL)/5.f, 0.f, 1.f) : vel[pos];
    pulse = (int)(0.001f*osr);
    eVco.trig(v); eVcf.trig(v); eVca.trig(v);
    lastVel = v;
  }

  void process(float* out, int n, const float* in = nullptr) {
    if (first) { for (int i = 0; i < NUM_PARAMS; ++i) sm[i] = p[i]; first = false; }
    const float pi = 3.14159265f;
    float kS = 1.f - exp2a(-1.f/(0.004f*sr*0.693f));
    for (int j = 0; j < n; ++j) {
      for (int i = 0; i < NUM_PARAMS; ++i) sm[i] += (p[i]-sm[i])*kS;
      float attFast = 1.f/(0.001f*osr), attVca = p[VCA_SLOW] > 0.5f ? 1.f/(0.1f*osr) : attFast;
      // decay = tempo per scendere di 60 dB
      float dVco = decay(VCO_DECAY, I_VCO_DEC);
      float dVcf = decay(VCF_DECAY, I_VCF_DEC);
      float dVca = decay(VCA_DECAY, I_VCA_DEC);
      int mode = (int)(p[SEQ_MODE] + 0.5f);
      bool sq1 = p[VCO1_WAVE] > 0.5f, sq2 = p[VCO2_WAVE] > 0.5f, hp = p[VCF_HP] > 0.5f;
      float k = sm[RESO] < 0.8f ? sm[RESO]*5.f : 4.f + (sm[RESO]-0.8f)*10.f;   // auto-oscilla oltre "ore 3"
      for (int o = 0; o < OS; ++o) {
        if (edge(I_RUN)) setRun(true);
        if (fell) setRun(false);
        if (edge(I_TRIG)) trigger();
        bool ext = src[I_CLOCK] >= 0;
        if (edge(I_CLOCK) && run) clockStep();
        if (run && !ext && !hostSync) {
          clock += clampf(p[TEMPO]*exp2a(cv(I_TEMPO)), 0.f, 2000.f)/osr;
          if (clock >= 1.f) { clock -= (int)clock; clockStep(); }
        }
        float sp1 = mode == 0 ? pitch[pos] : 0.f, sp2 = mode != 1 ? pitch[pos] : 0.f;
        float ev = eVco.tick(attFast, dVco), ef = eVcf.tick(attFast, dVcf), ea = eVca.tick(attVca, dVca);
        float f1 = clampf(sm[VCO1_FREQ]*exp2a(sp1 + cv(I_VCO1_CV) + ev*sm[VCO1_EG]*5.f), 0.05f, 20000.f);
        float f2 = clampf(sm[VCO2_FREQ]*exp2a(sp2 + cv(I_VCO2_CV) + ev*sm[VCO2_EG]*5.f), 0.05f, 20000.f);
        float w1, w2;
        float a = o1.tick(f1/osr, sq1, -1.f, w1);
        float fm = clampf(sm[FM] + cv(I_FM)/8.f, 0.f, 1.f);
        float inc2 = clampf((f2 + a*fm*fm*5000.f)/osr, -0.45f, 0.45f);
        float b = o2.tick(inc2, sq2, p[SYNC] > 0.5f ? w1 : -1.f, w2);
        seed = seed*1664525u + 1013904223u;
        float noise = (float)(int)seed * (1.f/2147483648.f);
        // il rumore e' generato a 4x: guadagno per riportarne l'energia in banda
        // EXT AUDIO (cavo o ingresso dal vivo) prende il posto del rumore
        float third = src[I_EXT] >= 0 ? cv(I_EXT)/5.f : (in ? clampf(in[j], -1.f, 1.f) : 1.6f*noise);
        float nl = clampf(sm[NOISE_LVL] + cv(I_NOISE_LVL)/8.f, 0.f, 1.f);
        float mix = 0.55f*(a*sm[VCO1_LVL] + b*sm[VCO2_LVL] + third*nl);
        mix += noise*1e-4f;   // innesca l'auto-oscillazione
        float oct = ef*sm[VCF_EG]*7.f + (src[I_VCF_MOD] >= 0 ? cv(I_VCF_MOD)/5.f : noise)*sm[NOISE_MOD]*sm[NOISE_MOD]*4.f;
        float fc = clampf(sm[CUTOFF]*exp2a(oct), 20.f, 20000.f);
        float w = pi*fc/osr;
        float g = sina(w)/cosa(w);
        float y = vcf.tick(mix, g, k, hp);
        float gain = clampf(ea + cv(I_VCA_CV)/8.f, 0.f, 1.5f);
        float amp = y*gain;
        outv[O_VCA] = clampf(amp*5.f, -5.f, 5.f);
        outv[O_VCA_EG] = ea*8.f; outv[O_VCF_EG] = ef*8.f; outv[O_VCO_EG] = ev*8.f;
        outv[O_VCO1] = a*5.f; outv[O_VCO2] = b*5.f;
        outv[O_TRIG] = pulse > 0 ? (--pulse, 5.f) : 0.f;
        outv[O_VEL] = vel[pos]*5.f; outv[O_PITCH] = pitch[pos];
        fir[wr] = amp; wr = (wr+1) % TAPS;
      }
      float acc = 0.f; int r = wr;
      for (int i = 0; i < TAPS; ++i) { acc += h[i]*fir[r]; if (++r == TAPS) r = 0; }
      out[j] = tanha(acc*sm[VOLUME]*1.6f);
    }
  }
private:
  float lastVel = 1.f;
  bool hostSync = false;
  // il CV si somma alla manopola (1 V = un'ottava di tempo), entro la sua corsa.
  // Con velocity alta il decay si allunga leggermente.
  float decay(int knob, int in) const {
    float t = clampf(sm[knob]*exp2a(cv(in)), 0.01f, 10.f) * (0.85f + 0.15f*lastVel);
    return exp2a(-9.966f/(t*osr));
  }
  int src[NUM_IN] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
  float outv[NUM_OUT] = {};
  bool gate[NUM_IN] = {}, fell = false;
  int pulse = 0;
  float cv(int in) const { return src[in] >= 0 ? outv[src[in]] : 0.f; }
  // fronte di salita (con isteresi); 'fell' segnala la discesa di RUN/STOP
  bool edge(int in) {
    if (in == I_RUN) fell = false;
    if (src[in] < 0) return false;
    float v = cv(in);
    if (!gate[in] && v > 2.f) { gate[in] = true; return true; }
    if (gate[in] && v < 1.f) { gate[in] = false; if (in == I_RUN) fell = true; }
    return false;
  }
  float sr = 48000.f, osr = 192000.f, clock = 1.f;
  float sm[NUM_PARAMS] = {}, h[TAPS] = {}, fir[TAPS] = {};
  int pos = 7, wr = 0; bool run = false, first = true;
  unsigned seed = 22222u;
  Osc o1, o2; Ladder vcf; Env eVco, eVcf, eVca;
};
}
