#include "../engine/engine.hpp"
#define EXPORT(n) __attribute__((export_name(#n)))
static p8::Engine e;
static float buf[2048], ibuf[2048];
static bool live = false;
extern "C" {
EXPORT(init)    void init(float sr) { e.init(sr); }
EXPORT(set)     void set_(int i, float v) { e.set(i, v); }
EXPORT(setStep) void setStep(int i, float p, float v) { e.setStep(i, p, v); }
EXPORT(patch)   void patch(int i, int o) { e.patch(i, o); }
EXPORT(running) int running() { return e.running(); }
EXPORT(run)     void run(int r) { e.setRun(r != 0); }
EXPORT(trigger) void trigger() { e.buttonTrigger(); }
EXPORT(advance) void advance() { e.buttonAdvance(); }
EXPORT(step)    int step() { return e.step(); }
EXPORT(process) float* process(int n) { e.process(buf, n > 2048 ? 2048 : n, live ? ibuf : nullptr); return buf; }
EXPORT(input)   float* input() { return ibuf; }
EXPORT(live)    void setLive(int on) { live = on != 0; }
// il compilatore puo' generare memset/memcpy
void* memset(void* d, int c, unsigned long n) { unsigned char* p = (unsigned char*)d; while (n--) *p++ = c; return d; }
void* memcpy(void* d, const void* s, unsigned long n) { unsigned char* p = (unsigned char*)d; const unsigned char* q = (const unsigned char*)s; while (n--) *p++ = *q++; return d; }
}
