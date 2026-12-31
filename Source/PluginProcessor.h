#pragma once
#include "Parameters.h"
#include "Presets.h"
#include "dsp/VocalChain.h"

class TrapVoiceProAudioProcessor : public juce::AudioProcessor,
                                   private juce::Timer
{
public:
    TrapVoiceProAudioProcessor();
    ~TrapVoiceProAudioProcessor() override { stopTimer(); }

    /** Cambia un parámetro como si lo moviera el usuario (FL lo registra). */
    void setParameter (const char* id, float value);

    /** Aplica un preset de fábrica (no toca tonalidad, escala, voz ni volúmenes). */
    void applyPreset (int index);

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { chain.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TRAP VOICE PRO"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    tvp::VocalChain chain;

    /** Tempo del proyecto de FL Studio (lo usará el delay de la Fase 4). */
    std::atomic<double> hostBpm { 120.0 };

private:
    void updateSettings() noexcept;
    void timerCallback() override;

    std::atomic<int> chainLatency { 0 };
    std::atomic<float> *tuneOn, *key, *scale, *range, *speed, *transition, *humanize, *flex, *vibrato;
    std::array<std::atomic<float>*, 12> notes {};
    std::atomic<float> *naturalVibrato, *intensity, *hardTune, *tracking, *reference, *transpose, *formant, *formantShift;

    std::atomic<float>* inputDb;
    std::atomic<float>* outputDb;
    std::atomic<float>* protectOn;
    std::atomic<float>* bypassOn;
    std::atomic<float>* mixPercent;
    int preparedBlockSize = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrapVoiceProAudioProcessor)
};
