#include "Processor.h"
#include "Editor.h"
#include <cmath>

namespace {
struct Def { const char* name; float min, max, def; int type; };   // 0 lineare, 1 logaritmico, 2 a scatti
// stesso ordine di p8::Param e stessi valori della versione web
const Def defs[p8::NUM_PARAMS] = {
  {"VCO 1 Freq",10,10000,55,1}, {"VCO 2 Freq",10,10000,82,1}, {"VCO 1 Wave",0,1,0,2}, {"VCO 2 Wave",0,1,0,2},
  {"VCO 1 EG Amount",-1,1,.3f,0}, {"VCO 2 EG Amount",-1,1,0,0}, {"VCO Decay",.01f,10,.08f,1}, {"Hard Sync",0,1,0,2},
  {"FM 1-2",0,1,0,0}, {"Seq Pitch Mod",0,2,0,2}, {"VCO 1 Level",0,1,.8f,0}, {"VCO 2 Level",0,1,0,0},
  {"Noise Level",0,1,0,0}, {"Cutoff",20,20000,800,1}, {"Resonance",0,1,.2f,0}, {"VCF Mode",0,1,0,2},
  {"VCF Decay",.01f,10,.25f,1}, {"VCF EG Amount",-1,1,.3f,0}, {"Noise VCF Mod",0,1,0,0}, {"VCA Decay",.01f,10,.4f,1},
  {"VCA Attack",0,1,0,2}, {"Volume",0,1,.6f,0}, {"Tempo",.7f,700,8,1} };

juce::AudioProcessorValueTreeState::ParameterLayout layout() {
  juce::AudioProcessorValueTreeState::ParameterLayout l;
  auto add = [&](const juce::String& id, const juce::String& name, juce::NormalisableRange<float> r, float def) {
    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, 1}, name, r, def));
  };
  for (int i = 0; i < p8::NUM_PARAMS; ++i) {
    const auto& d = defs[i];
    juce::NormalisableRange<float> r(d.min, d.max, d.type == 2 ? 1.f : 0.f);
    if (d.type == 1)
      r = { d.min, d.max,
            [](float a, float b, float n) { return a * std::pow(b / a, n); },
            [](float a, float b, float v) { return std::log(v / a) / std::log(b / a); } };
    add("p" + juce::String(i), d.name, r, d.def);
  }
  const float v[8] = {1,.5f,.7f,.5f,.9f,.5f,.7f,.6f};
  for (int i = 0; i < 8; ++i) add("pitch" + juce::String(i), "Step " + juce::String(i+1) + " Pitch", {-5.f, 5.f}, 0.f);
  for (int i = 0; i < 8; ++i) add("vel" + juce::String(i), "Step " + juce::String(i+1) + " Velocity", {0.f, 1.f}, v[i]);
  l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"sync", 1}, "Sync",
        juce::StringArray{"Libero", "1/8", "1/16", "1/32"}, 2));
  return l;
}
}

Processor::Processor()
  : AudioProcessor(BusesProperties()
      .withInput("Ext Audio", juce::AudioChannelSet::stereo(), false)
      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
    state(*this, nullptr, "PULSO8", layout()) {
  for (auto& p : patch) p = -1;
  for (int i = 0; i < p8::NUM_PARAMS; ++i) params[(size_t)i] = state.getRawParameterValue("p" + juce::String(i));
  for (int i = 0; i < 8; ++i) {
    pitch[(size_t)i] = state.getRawParameterValue("pitch" + juce::String(i));
    vel[(size_t)i] = state.getRawParameterValue("vel" + juce::String(i));
  }
  sync = state.getRawParameterValue("sync");
}

bool Processor::isBusesLayoutSupported(const BusesLayout& l) const {
  auto out = l.getMainOutputChannelSet(), in = l.getMainInputChannelSet();
  return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
      && (in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void Processor::prepareToPlay(double sampleRate, int blockSize) {
  engine.init((float)sampleRate);
  mono.assign((size_t)juce::jmax(blockSize, 8192), 0.f);
  side.assign(mono.size(), 0.f);
  lastStep = -1000000;
  setLatencySamples(12);   // filtro di decimazione
}

void Processor::render(float* out, const float* in, int n) { if (n > 0) engine.process(out, n, in); }

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
  juce::ScopedNoDenormals noDenormals;
  const int n = juce::jmin(buffer.getNumSamples(), (int)mono.size());

  for (int i = 0; i < p8::NUM_PARAMS; ++i) engine.set(i, params[(size_t)i]->load());
  for (int i = 0; i < 8; ++i) engine.setStep(i, pitch[(size_t)i]->load(), vel[(size_t)i]->load());
  for (int i = 0; i < p8::NUM_IN; ++i) engine.patch(i, patch[(size_t)i].load());

  // sidechain -> EXT AUDIO (va copiato prima di scrivere l'uscita: il buffer e' condiviso)
  const float* ext = nullptr;
  if (auto* bus = getBus(true, 0); bus != nullptr && bus->isEnabled()) {
    auto in = getBusBuffer(buffer, true, 0);
    if (in.getNumChannels() > 0) { juce::FloatVectorOperations::copy(side.data(), in.getReadPointer(0), n); ext = side.data(); }
  }

  const int division = (int)sync->load();
  double ppq = 0.0, ppqPerSample = 0.0; bool playing = false;
  if (division > 0)
    if (auto* head = getPlayHead())
      if (auto pos = head->getPosition()) {
        playing = pos->getIsPlaying();
        ppq = pos->getPpqPosition().orFallback(0.0);
        ppqPerSample = pos->getBpm().orFallback(120.0) / 60.0 / getSampleRate();
      }
  // il sync vale solo mentre la DAW suona: da ferma, Run usa il tempo interno
  engine.setHostSync(playing);
  if (playing != hostWasPlaying) { engine.setRun(playing); hostWasPlaying = playing; lastStep = -1000000; }

  int request = runRequest.exchange(-1);
  if (request >= 0 && !playing) engine.setRun(request != 0);
  for (int k = triggers.exchange(0); k > 0; --k) engine.buttonTrigger();
  for (int k = advances.exchange(0); k > 0; --k) engine.buttonAdvance();
  for (const auto m : midi) if (m.getMessage().isNoteOn()) { engine.buttonTrigger(); break; }

  int done = 0;
  if (playing) {
    const double perBeat = division == 1 ? 2.0 : division == 2 ? 4.0 : 8.0;
    for (int i = 0; i < n; ++i) {
      const auto step = (long long)std::floor((ppq + i * ppqPerSample) * perBeat + 1.0e-6);
      if (step != lastStep) {
        render(mono.data() + done, ext ? ext + done : nullptr, i - done);
        done = i; lastStep = step;
        engine.hostStep((int)(((step % 8) + 8) % 8));
      }
    }
  }
  render(mono.data() + done, ext ? ext + done : nullptr, n - done);

  auto out = getBusBuffer(buffer, false, 0);
  for (int c = 0; c < out.getNumChannels(); ++c) out.copyFrom(c, 0, mono.data(), n);

  int w = scopeWrite.load();
  for (int i = 0; i < n; ++i) { scope[(size_t)w] = mono[(size_t)i]; w = (w + 1) % scopeSize; }
  scopeWrite = w;
  stepInfo = engine.step() + (engine.running() ? 8 : 0);
}

void Processor::getStateInformation(juce::MemoryBlock& data) {
  auto tree = state.copyState();
  juce::StringArray cables;
  for (auto& p : patch) cables.add(juce::String(p.load()));
  tree.setProperty("patch", cables.joinIntoString(","), nullptr);
  if (auto xml = tree.createXml()) copyXmlToBinary(*xml, data);
}

void Processor::setStateInformation(const void* data, int size) {
  if (auto xml = getXmlFromBinary(data, size)) {
    auto tree = juce::ValueTree::fromXml(*xml);
    auto cables = juce::StringArray::fromTokens(tree.getProperty("patch").toString(), ",", "");
    for (int i = 0; i < p8::NUM_IN; ++i) patch[(size_t)i] = i < cables.size() ? cables[i].getIntValue() : -1;
    state.replaceState(tree);
  }
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
