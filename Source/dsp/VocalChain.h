#pragma once
#include "GainStage.h"
#include "SafetyClipper.h"
#include "LevelMeter.h"

namespace tvp
{
/** Cadena de señal. Los módulos de las fases siguientes se insertan entre la
    ganancia de entrada y la de salida. */
class VocalChain
{
public:
    struct Settings
    {
        float inputDb = 0.0f, outputDb = 0.0f;
        bool protect = true, bypass = false;
    };

    void setSettings (const Settings& s) noexcept
    {
        input.setGainDb (s.inputDb);
        output.setGainDb (s.outputDb);
        clipper.setEnabled (s.protect);
        bypassAmount.setTargetValue (s.bypass ? 1.0f : 0.0f);
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        for (auto* m : modules())
            m->prepare (sampleRate, maxBlockSize, numChannels);

        dry.setSize (numChannels, maxBlockSize);
        bypassAmount.reset (sampleRate, 0.01);
        reset();
    }

    void reset()
    {
        for (auto* m : modules())
            m->reset();
        bypassAmount.setCurrentAndTargetValue (bypassAmount.getTargetValue());
    }

    int getLatencySamples() noexcept
    {
        int total = 0;
        for (auto* m : modules())
            total += m->getLatencySamples();
        return total;
    }

    /** buffer no puede ser mayor que maxBlockSize (lo garantiza el procesador). */
    void process (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples  = buffer.getNumSamples();
        const int numChannels = juce::jmin (buffer.getNumChannels(), dry.getNumChannels());

        // Un NaN o infinito de otro plugin dejaría los filtros mudos para siempre.
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                if (! std::isfinite (data[i]))
                    data[i] = 0.0f;
            dry.copyFrom (ch, 0, data, numSamples);
        }

        inputMeter.push (buffer);

        for (auto* m : modules())
            m->process (buffer);

        // Bypass con fundido de 10 ms entre señal procesada y original.
        for (int i = 0; i < numSamples; ++i)
        {
            const float b = bypassAmount.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float& s = buffer.getWritePointer (ch)[i];
                s += b * (dry.getReadPointer (ch)[i] - s);
            }
        }

        outputMeter.push (buffer);
    }

    LevelMeter inputMeter, outputMeter;

private:
    std::array<AudioModule*, 3> modules() noexcept { return { &input, &output, &clipper }; }

    GainStage input, output;
    SafetyClipper clipper;
    juce::AudioBuffer<float> dry;
    juce::SmoothedValue<float> bypassAmount { 0.0f };
};
}
