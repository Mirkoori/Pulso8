#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "../engine/engine.hpp"

class Processor final : public juce::AudioProcessor {
public:
  Processor();
  void prepareToPlay(double sampleRate, int blockSize) override;
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout&) const override;
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const juce::String getName() const override { return "PULSO-8"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 10.0; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock&) override;
  void setStateInformation(const void*, int) override;

  juce::AudioProcessorValueTreeState state;

  // scambio con l'interfaccia (mai accesso diretto al motore)
  std::array<std::atomic<int>, p8::NUM_IN> patch;
  std::atomic<int> triggers { 0 }, advances { 0 }, runRequest { -1 }, stepInfo { 7 };
  static constexpr int scopeSize = 4096;
  std::array<std::atomic<float>, scopeSize> scope {};
  std::atomic<int> scopeWrite { 0 };

private:
  void render(float* out, const float* in, int numSamples);
  p8::Engine engine;
  std::array<std::atomic<float>*, p8::NUM_PARAMS> params {};
  std::array<std::atomic<float>*, 8> pitch {}, vel {};
  std::atomic<float>* sync = nullptr;
  std::vector<float> mono, side;
  long long lastStep = -1000000;
  bool hostWasPlaying = false;
};
