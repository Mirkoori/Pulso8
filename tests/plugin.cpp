// prova del plugin senza interfaccia: scene, catena, salvataggio del progetto e preset
#include "../plugin/Processor.h"
#include <cstdio>
int main() {
  juce::ScopedJuceInitialiser_GUI gui;
  int bad = 0;
  auto check = [&](bool ok, const char* what) { std::printf("%s %s\n", ok ? "OK " : "NO ", what); if (!ok) ++bad; };
  auto make = [] { auto p = std::make_unique<Processor>(); p->enableAllBuses(); p->prepareToPlay(48000, 512); return p; };
  auto get = [](Processor& p, const char* id) { return p.state.getRawParameterValue(id)->load(); };
  juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer midi;
  auto run = [&](Processor& p, int blocks) { for (int i = 0; i < blocks; ++i) { buf.clear(); p.processBlock(buf, midi); } };

  auto a = make();
  a->setValue("p22", 16.f);
  for (int i = 0; i < 3; ++i) { a->setValue("p13", 500.f * (float)(i + 1)); a->patch[8] = i == 1 ? 1 : -1; a->saveScene(i); }
  a->chain.s[0].reps = 2;
  a->setValue("chain", 1.f); a->runRequest = 1;
  juce::String order; int last = -1;
  for (int i = 0; i < 700; ++i) { run(*a, 1); const int s = (int)get(*a, "scene"); if (s != last) { order << s; last = s; } }
  check(order.startsWith("012312") || order.startsWith("12312"), "catena in ordine");
  std::printf("    ordine %s\n", order.toRawUTF8());

  a->setValue("chain", 0.f); run(*a, 1);
  a->setValue("scene", 2.f); run(*a, 1);
  check(std::abs(get(*a, "p13") - 1000.f) < 1.f && a->patch[8] == 1, "richiamo da parametro (MIDI)");
  a->setValue("p13", 4000.f); a->loadRequest = 1; run(*a, 1);
  check(std::abs(get(*a, "p13") - 1000.f) < 1.f, "richiamo della stessa scena dopo una modifica");

  a->setValue("p13", 4321.f); run(*a, 1);
  juce::MemoryBlock data; a->getStateInformation(data);
  auto b = make(); b->setStateInformation(data.getData(), (int)data.getSize()); run(*b, 2);
  check(std::abs(get(*b, "p13") - 4321.f) < 1.f, "riapertura: le modifiche non vengono sovrascritte");
  check(b->chain.s[2].used && b->chain.s[0].reps == 2 && !b->chain.s[3].used, "riapertura: scene salvate");

  const juce::String name = "prova-automatica";
  check(a->savePreset(name), "preset salvato");
  auto c = make();
  check(c->loadPreset(name), "preset caricato"); run(*c, 2);
  check(std::abs(get(*c, "p13") - 4321.f) < 1.f && c->chain.s[1].used, "preset: suono e scene");
  Processor::presetFolder().getChildFile(name + ".p8").deleteFile();
  return bad;
}
