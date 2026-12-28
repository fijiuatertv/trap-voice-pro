#pragma once
#include "PluginProcessor.h"

/** Interfaz provisional de la Fase 1; el diseño completo llega en la Fase 5. */
class TrapVoiceProAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit TrapVoiceProAudioProcessorEditor (TrapVoiceProAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawMeter (juce::Graphics&, juce::Rectangle<int>, float level, const juce::String& name) const;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    TrapVoiceProAudioProcessor& processor;
    juce::Slider inputSlider, outputSlider;
    juce::Label inputLabel, outputLabel;
    juce::ToggleButton protectButton { "Protector de clipping" }, bypassButton { "Bypass" };
    SliderAttachment inputAttachment, outputAttachment;
    ButtonAttachment protectAttachment, bypassAttachment;
    float inputLevel = 0.0f, outputLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrapVoiceProAudioProcessorEditor)
};
