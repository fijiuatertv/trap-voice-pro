#pragma once
#include "PluginProcessor.h"

/** Interfaz funcional de las Fases 1-3; el diseño definitivo llega en la Fase 5. */
class TrapVoiceProAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit TrapVoiceProAudioProcessorEditor (TrapVoiceProAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<APVTS::ButtonAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
    };

    void timerCallback() override;
    void drawMeter (juce::Graphics&, juce::Rectangle<int>, float level, const juce::String& name) const;
    void applyStyle (bool hard);

    TrapVoiceProAudioProcessor& processor;

    std::array<Knob, 8> knobs;      // 0-4 autotune, 5-7 entrada, mezcla y salida
    std::array<Toggle, 3> toggles;  // autotune, protector, bypass
    std::array<Toggle, 12> noteToggles;
    std::array<Choice, 3> choices;  // tonalidad, escala, tipo de voz
    juce::TextButton naturalButton { "Natural" }, hardButton { "Hard Tune" },
                     useKeyButton { "Usar tonalidad detectada" };
    float inputLevel = 0.0f, outputLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrapVoiceProAudioProcessorEditor)
};
