#pragma once
#include "AudioModule.h"
#include "PitchDetector.h"
#include "PitchCorrector.h"
#include "PsolaShifter.h"
#include <atomic>

namespace tvp
{
/** Autotune completo: detección -> nota objetivo -> resíntesis PSOLA. */
class AutoTune : public AudioModule
{
public:
    enum class Range { low = 0, mid, high };   // nota más grave: 70 / 100 / 150 Hz

    void setSettings (const TuneSettings& s, bool shouldBeOn, Range newRange) noexcept
    {
        settings = s;
        enabled = shouldBeOn;
        if (newRange != range) { range = newRange; applyRange(); }
    }

    void prepare (double newSampleRate, int, int numChannels) override
    {
        sampleRate = newSampleRate;
        channels = std::min (numChannels, 2);
        detector.prepare (sampleRate);
        shifter.prepare (channels, (int) std::ceil (sampleRate / 70.0));
        hop = std::max (32, (int) (sampleRate * 0.005));
        applyRange();
        reset();
    }

    void reset() override
    {
        detector.reset();
        shifter.reset();
        corrector.reset();
        keyDetector.reset();
        untilAnalysis = hop;
        analyses = unvoicedCount = 0;
        voiced = false;
        ratio = 1.0f;
        period = (float) (sampleRate / 200.0);
        detectedMidi.store (-1.0f);
        detectedKey.store (-1);
    }

    int getLatencySamples() const noexcept override { return shifter.getLatency(); }

    void process (juce::AudioBuffer<float>& buffer) noexcept override
    {
        const int numChannels = std::min (buffer.getNumChannels(), channels);
        float frame[2] {};

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float sum = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                frame[ch] = buffer.getSample (ch, i);
                sum += frame[ch];
            }
            detector.push (sum / (float) numChannels);

            if (--untilAnalysis <= 0)
            {
                untilAnalysis = hop;
                analyse();
            }

            // Desactivado sigue pasando por aquí: la latencia no cambia y no hay saltos.
            shifter.processSample (frame, numChannels, period, enabled ? ratio : 1.0f, voiced && enabled);

            for (int ch = 0; ch < numChannels; ++ch)
                buffer.setSample (ch, i, frame[ch]);
        }
    }

    // Lectura desde la interfaz.
    std::atomic<float> detectedMidi { -1.0f }, targetMidi { -1.0f };
    std::atomic<int> detectedKey { -1 };
    std::atomic<bool> detectedMinor { false };

private:
    void applyRange() noexcept
    {
        constexpr double lowest[] { 70.0, 100.0, 150.0 };
        shifter.setMaxPeriod ((int) std::ceil (sampleRate / lowest[(int) range]));
    }

    void analyse() noexcept
    {
        const float dt = (float) (hop / sampleRate);
        const float hz = detector.detect();

        if (hz > 0.0f)
        {
            const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
            const float semitones = corrector.process (midi, dt, settings);
            ratio = std::exp2 (semitones / 12.0f);
            period = (float) (sampleRate / hz);
            voiced = true;
            unvoicedCount = 0;
            keyDetector.add (midi, dt);
            detectedMidi.store (midi);
            targetMidi.store (corrector.getTarget());
        }
        else if (++unvoicedCount > 2)   // tolera huecos de 10 ms
        {
            voiced = false;
            ratio = 1.0f;
            corrector.reset();
            detectedMidi.store (-1.0f);
        }

        if (++analyses % 100 == 0)
        {
            keyDetector.analyse();
            detectedKey.store (keyDetector.getKey());
            detectedMinor.store (keyDetector.isMinor());
        }
    }

    PitchDetector detector;
    PitchCorrector corrector;
    KeyDetector keyDetector;
    PsolaShifter shifter;
    TuneSettings settings;
    Range range = Range::mid;
    double sampleRate = 48000.0;
    int channels = 2, hop = 240, untilAnalysis = 240, analyses = 0, unvoicedCount = 0;
    float ratio = 1.0f, period = 240.0f;
    bool voiced = false, enabled = true;
};
}
