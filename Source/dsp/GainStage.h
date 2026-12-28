#pragma once
#include "AudioModule.h"

namespace tvp
{
/** Ganancia en dB con rampa de 20 ms para evitar clicks al automatizar. */
class GainStage : public AudioModule
{
public:
    void setGainDb (float db) noexcept { gain.setTargetValue (juce::Decibels::decibelsToGain (db)); }

    void prepare (double sampleRate, int, int) override { gain.reset (sampleRate, 0.02); reset(); }
    void reset() override { gain.setCurrentAndTargetValue (gain.getTargetValue()); }

    void process (juce::AudioBuffer<float>& buffer) noexcept override
    {
        gain.applyGain (buffer, buffer.getNumSamples());
    }

private:
    juce::SmoothedValue<float> gain { 1.0f };
};
}
