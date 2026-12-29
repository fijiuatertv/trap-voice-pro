#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace tvp
{
/** Mezcla la señal original con la procesada. La original se retrasa lo mismo
    que la latencia de la cadena para que no haya efecto de filtro peine. */
class DryWetMixer
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels, int maxLatency)
    {
        ring.setSize (numChannels, maxLatency + maxBlockSize + 1);
        delayed.setSize (numChannels, maxBlockSize);
        mix.reset (sampleRate, 0.02);
        reset();
    }

    void reset()
    {
        ring.clear();
        position = 0;
        mix.setCurrentAndTargetValue (mix.getTargetValue());
    }

    void setLatency (int samples) noexcept { latency = samples; }
    void setMix (float proportion) noexcept { mix.setTargetValue (proportion); }

    /** Guarda la señal original (antes de procesar). */
    void pushDry (const juce::AudioBuffer<float>& buffer) noexcept
    {
        const int size = ring.getNumSamples();
        for (int ch = 0; ch < delayed.getNumChannels(); ++ch)
        {
            const float* in = buffer.getReadPointer (ch);
            float* store = ring.getWritePointer (ch);
            float* out = delayed.getWritePointer (ch);
            int w = position;
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                store[w] = in[i];
                out[i] = store[(w - latency + size) % size];
                w = (w + 1) % size;
            }
        }
        position = (position + buffer.getNumSamples()) % size;
    }

    /** buffer = original + mix * bypass * (procesada - original). */
    void mixInto (juce::AudioBuffer<float>& buffer, juce::SmoothedValue<float>& bypass) noexcept
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float wet = mix.getNextValue() * (1.0f - bypass.getNextValue());
            for (int ch = 0; ch < delayed.getNumChannels(); ++ch)
            {
                float& s = buffer.getWritePointer (ch)[i];
                const float d = delayed.getReadPointer (ch)[i];
                s = d + wet * (s - d);
            }
        }
    }

private:
    juce::AudioBuffer<float> ring, delayed;
    juce::SmoothedValue<float> mix { 1.0f };
    int position = 0, latency = 0;
};
}
