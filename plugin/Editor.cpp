#include "Editor.h"
#include <BinaryData.h>

juce::WebBrowserComponent::Options Editor::options() {
  using Web = juce::WebBrowserComponent;
  return Web::Options()
    .withBackend(Web::Options::Backend::webview2)   // ignorato su macOS e Linux
    .withWinWebView2Options(Web::Options::WinWebView2()
        .withUserDataFolder(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("PULSO8")))
    .withNativeIntegrationEnabled()
    .withEventListener("msg", [this](const juce::var& v) { handle(v["m"]); })
    .withResourceProvider([](const juce::String& path) -> std::optional<Web::Resource> {
      if (path != "/" && path != "/index.html") return std::nullopt;
      const auto* begin = reinterpret_cast<const std::byte*>(BinaryData::PULSO8_html);
      return Web::Resource{ { begin, begin + BinaryData::PULSO8_htmlSize }, "text/html; charset=utf-8" };
    });
}

Editor::Editor(Processor& p) : AudioProcessorEditor(p), processor(p), web(options()) {
  addAndMakeVisible(web);
  setResizable(true, true);
  setResizeLimits(800, 500, 2200, 1400);
  setSize(1200, 750);
  web.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
  startTimerHz(30);
}

Editor::~Editor() {
  stopTimer();
  for (auto& id : gestures) if (auto* p = processor.state.getParameter(id)) p->endChangeGesture();
}

void Editor::handle(const juce::var& m) {
  const auto name = m[0].toString();
  auto changed = [this] { processor.updateHostDisplay(
      juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true)); };
  if (name == "ready") { ready = true; listPresets(); lastState.clear(); }
  else if (name == "sceneSave") { processor.saveScene((int)m[1]); processor.setValue("scene", (float)((int)m[1] + 1)); changed(); }
  else if (name == "sceneClear") { processor.clearScene((int)m[1]); changed(); }
  else if (name == "sceneLoad") { processor.setValue("chain", 0.f); processor.loadRequest = (int)m[1]; }
  else if (name == "sceneReps") {
    const int i = (int)m[1];
    if (i >= 0 && i < p8::NUM_SCENES) {
      { const juce::SpinLock::ScopedLockType lock(processor.sceneLock); processor.chain.s[i].reps = juce::jlimit(1, 16, (int)m[2]); }
      changed();
    }
  }
  else if (name == "chain") processor.setValue("chain", (float)(int)m[1]);
  else if (name == "presetSave") { if (processor.savePreset(m[1].toString())) listPresets(); }
  else if (name == "presetLoad") processor.loadPreset(m[1].toString());
  else if (name == "presetDelete") {
    Processor::presetFolder().getChildFile(juce::File::createLegalFileName(m[1].toString()) + ".p8").deleteFile();
    listPresets();
  }
  else if (name == "set" || name == "setStep") {
    auto put = [this](const juce::String& id, float value) {
      if (auto* p = processor.state.getParameter(id)) {
        const float n = p->convertTo0to1(value);
        if (std::abs(n - p->getValue()) < 1.0e-6f) return;
        const bool own = gestures.count(id) == 0;
        if (own) p->beginChangeGesture();
        p->setValueNotifyingHost(n);
        if (own) p->endChangeGesture();
      }
    };
    if (name == "set") put(m[1].toString() == "sync" ? juce::String("sync") : "p" + m[1].toString(), (float)m[2]);
    else { put("pitch" + m[1].toString(), (float)m[2]); put("vel" + m[1].toString(), (float)m[3]); }
  }
  else if (name == "gesture") {
    const auto id = m[1].toString();
    if (auto* p = processor.state.getParameter(id)) {
      if ((int)m[2] != 0) { if (gestures.insert(id).second) p->beginChangeGesture(); }
      else if (gestures.erase(id) > 0) p->endChangeGesture();
    }
  }
  else if (name == "patch") {
    const int in = (int)m[1];
    if (in >= 0 && in < p8::NUM_IN) { processor.patch[(size_t)in] = (int)m[2]; processor.updateHostDisplay(
        juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true)); }
  }
  else if (name == "run") processor.runRequest = (int)m[1];
  else if (name == "trigger") ++processor.triggers;
  else if (name == "advance") ++processor.advances;
}

void Editor::listPresets() {
  auto files = Processor::presetFolder().findChildFiles(juce::File::findFiles, false, "*.p8");
  files.sort();
  presets.clear();
  for (const auto& f : files) presets.add(f.getFileNameWithoutExtension());
}

juce::var Editor::snapshot() const {
  auto value = [this](const juce::String& id) { return (double)processor.state.getRawParameterValue(id)->load(); };
  juce::Array<juce::var> p, pitch, vel, patch;
  for (int i = 0; i < p8::NUM_PARAMS; ++i) p.add(value("p" + juce::String(i)));
  for (int i = 0; i < 8; ++i) { pitch.add(value("pitch" + juce::String(i))); vel.add(value("vel" + juce::String(i))); }
  for (auto& c : processor.patch) patch.add(c.load());
  auto* o = new juce::DynamicObject();
  o->setProperty("p", p); o->setProperty("pitch", pitch); o->setProperty("vel", vel);
  o->setProperty("patch", patch); o->setProperty("sync", (int)value("sync"));
  juce::Array<juce::var> used, reps;
  { const juce::SpinLock::ScopedLockType lock(processor.sceneLock);
    for (const auto& sc : processor.chain.s) { used.add(sc.used); reps.add(sc.reps); } }
  o->setProperty("used", used); o->setProperty("reps", reps);
  o->setProperty("scene", (int)value("scene") - 1); o->setProperty("chain", value("chain") > 0.5);
  o->setProperty("presets", presets);
  return juce::var(o);
}

void Editor::timerCallback() {
  if (!ready) return;
  const auto now = snapshot();
  const auto text = juce::JSON::toString(now, true);
  if (text != lastState) { lastState = text; web.emitEventIfBrowserIsVisible("state", now); }
  web.emitEventIfBrowserIsVisible("step", processor.stepInfo.load());
  juce::Array<juce::var> wave;
  wave.ensureStorageAllocated(Processor::scopeSize);
  const int w = processor.scopeWrite.load();
  for (int i = 0; i < Processor::scopeSize; ++i)
    wave.add((double)processor.scope[(size_t)((w + i) % Processor::scopeSize)].load());
  web.emitEventIfBrowserIsVisible("scope", wave);
}
