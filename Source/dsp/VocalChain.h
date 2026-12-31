#pragma once
#include "GainStage.h"
#include "SafetyClipper.h"
#include "LevelMeter.h"
#include "DryWetMixer.h"
#include "AutoTune.h"

namespace tvp
{
/** Cadena de señal. Los módulos de las fases siguientes se insertan entre la
    ganancia de entrada y la de salida. */
class VocalChain
{
public:
    struct Settings
    {
        float inputDb = 0.0f, outputDb = 0.0f, mix = 1.0f;
        bool protect = true, bypass = false;
        TuneSettings tune;
        bool tuneOn = true;
        AutoTune::Range range = AutoTune::Range::mid;
        AutoTune::Voice voice;
    };

    void setSettings (const Settings& s) noexcept
    {
        input.setGainDb (s.inputDb);
        output.setGainDb (s.outputDb);
        clipper.setEnabled (s.protect);
        autoTune.setSettings (s.tune, s.tuneOn, s.range, s.voice);
        mixer.setMix (s.mix);
        bypassAmount.setTargetValue (s.bypass ? 1.0f : 0.0f);
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        for (auto* m : modules())
            m->prepare (sampleRate, maxBlockSize, numChannels);

        channels = numChannels;
        mixer.prepare (sampleRate, maxBlockSize, numChannels, maxLatencySamples);
        mixer.setLatency (getLatencySamples());
        bypassAmount.reset (sampleRate, 0.01);
        reset();
    }

    void reset()
    {
        for (auto* m : modules())
            m->reset();
        mixer.reset();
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
        const int numChannels = juce::jmin (buffer.getNumChannels(), channels);

        // Un NaN o infinito de otro plugin dejaría los filtros mudos para siempre.
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                if (! std::isfinite (data[i]))
                    data[i] = 0.0f;
        }

        mixer.setLatency (getLatencySamples());
        mixer.pushDry (buffer);

        inputMeter.push (buffer);

        for (auto* m : modules())
            m->process (buffer);

        // Dry/Wet y bypass global con fundido, ambos compensados en latencia.
        mixer.mixInto (buffer, bypassAmount);

        outputMeter.push (buffer);
    }

    LevelMeter inputMeter, outputMeter;
    AutoTune autoTune;

private:
    std::array<AudioModule*, 4> modules() noexcept { return { &input, &autoTune, &output, &clipper }; }

    GainStage input, output;
    SafetyClipper clipper;
    DryWetMixer mixer;
    static constexpr int maxLatencySamples = 16384;
    int channels = 0;
    juce::SmoothedValue<float> bypassAmount { 0.0f };
};
}
