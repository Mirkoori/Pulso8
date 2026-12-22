#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include <set>
#include "Processor.h"

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
  explicit Editor(Processor&);
  ~Editor() override;
  void resized() override { web.setBounds(getLocalBounds()); }
private:
  void timerCallback() override;
  void handle(const juce::var& message);
  juce::var snapshot() const;
  void listPresets();
  juce::Array<juce::var> presets;
  juce::WebBrowserComponent::Options options();

  Processor& processor;
  std::set<juce::String> gestures;
  juce::String lastState;
  bool ready = false;
  juce::WebBrowserComponent web;
};
