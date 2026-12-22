#include "../engine/engine.hpp"
#include <cstdio>
#include <cmath>
#include <chrono>
using namespace p8;
int main(){
  static float out[48000*4];
  auto fresh=[&](Engine&e){e.init(48000);float d[NUM_PARAMS]={55,82,0,0,0,0,.08f,0,0,0,.8f,0,0,20000,0,0,.25f,0,0,10,0,.6f,8};for(int i=0;i<NUM_PARAMS;i++)e.set(i,d[i]);};
  auto freq=[&](int a,int b){int c=0,first=-1,last=0;for(int i=a+1;i<b;i++)if(out[i-1]<0&&out[i]>=0){if(first<0)first=i;else c++;last=i;}return c?48000.0*c/(last-first):0.0;};
  {Engine e;fresh(e);e.set(VCO1_FREQ,440);e.trigger();e.process(out,48000);printf("tono 440 -> %.1f Hz\n",freq(4800,48000));}
  {Engine e;fresh(e);e.set(VCO1_LVL,0);e.set(CUTOFF,1000);e.set(RESO,1);e.trigger();e.process(out,48000);float pk=0;for(int i=24000;i<48000;i++)pk=fmaxf(pk,fabsf(out[i]));printf("autoosc: %.1f Hz picco %.3f\n",freq(24000,48000),pk);}
  {Engine e;fresh(e);for(int i=0;i<NUM_PARAMS;i++){ }e.set(TEMPO,700);e.set(FM,1);e.set(RESO,1);e.set(VCO2_LVL,1);e.set(NOISE_LVL,1);e.set(SYNC,1);e.set(NOISE_MOD,1);e.setRun(true);
   auto t=std::chrono::steady_clock::now();e.process(out,48000*4);double s=std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();
   int bad=0;for(float v:out)if(!(fabsf(v)<=1.f))bad++;printf("stress: campioni non validi %d, %.0fx tempo reale\n",bad,4/s);}
}

// ---- patchbay: ogni ingresso deve cambiare il comportamento
#include <vector>
struct PB{ static std::vector<float> render(int in,int out){
  Engine e;e.init(48000);float d[NUM_PARAMS]={110,165,0,0,.3f,0,.1f,0,.2f,0,.7f,.3f,.2f,1500,.3f,0,.25f,.3f,.5f,.3f,0,.6f,8};
  for(int i=0;i<NUM_PARAMS;i++)e.set(i,d[i]);
  for(int i=0;i<8;i++)e.setStep(i,(i%3)*.5f-.3f,.4f+.08f*i);
  if(in>=0)e.patch(in,out);
  std::vector<float>v(96000);e.setRun(true);e.process(v.data(),96000);return v;}};
struct RunPB{RunPB(){
  auto base=PB::render(-1,-1);
  int def[NUM_IN]={O_VCO1,O_VCA_EG,O_PITCH,O_VEL,O_VCO1,O_VEL,O_VCA_EG,O_VEL,O_PITCH,O_PITCH,O_VCA_EG,O_PITCH,O_PITCH,O_VCO_EG,O_VCO1};
  for(int i=0;i<NUM_IN;i++){auto v=PB::render(i,def[i]);double diff=0;int bad=0;for(int k=0;k<96000;k++){diff+=fabs(v[k]-base[k]);if(!(fabsf(v[k])<=1.f))bad++;}
    printf("in %2d <- out %d: diff %.4f non validi %d\n",i,def[i],diff/96000,bad);}
}} runpb;

// ---- comportamento da manuale
struct RunB{RunB(){
  auto fresh=[](Engine&e){e.init(48000);float d[NUM_PARAMS]={220,220,0,0,0,0,.1f,0,0,0,.8f,0,.8f,8000,0,0,.25f,0,0,.2f,0,.6f,8};for(int i=0;i<NUM_PARAMS;i++)e.set(i,d[i]);};
  std::vector<float>v(48000),in(48000);auto peak=[&]{float p=0;for(float x:v)p=fmaxf(p,fabsf(x));return p;};
  auto chk=[](const char*n,bool ok){printf("%s %s\n",ok?"OK ":"NO ",n);};
  {Engine e;fresh(e);e.setRun(true);e.process(v.data(),100);int s=e.step();e.buttonAdvance();chk("ADVANCE ignorato in run",e.step()==s);}
  {Engine e;fresh(e);int s=e.step();e.buttonAdvance();e.process(v.data(),48000);chk("ADVANCE da fermo: avanza muto",e.step()==((s+1)&7)&&peak()<1e-4f);}
  {Engine e;fresh(e);e.buttonTrigger();e.process(v.data(),48000);chk("TRIGGER da fermo suona",peak()>.05f);}
  {Engine e;fresh(e);e.patch(I_TRIG,O_PITCH);int s=e.step();e.setRun(true);e.process(v.data(),30000);v.assign(48000,0);e.process(v.data(),12000);chk("cavo in TRIGGER: clock avanza, niente suono",e.step()!=s&&peak()<1e-4f);}
  {Engine e;fresh(e);e.patch(I_CLOCK,O_VCO1);int s=e.step();e.process(v.data(),48000);chk("ADV/CLOCK fermo: non avanza",e.step()==s);}
  {Engine e;fresh(e);e.set(VCO1_LVL,0);e.set(NOISE_LVL,.8f);for(int i=0;i<48000;i++)in[i]=0;e.buttonTrigger();e.process(v.data(),48000,in.data());chk("ingresso vivo sostituisce il rumore",peak()<.01f);}
}} runb;
