#pragma once
#include "AudioModule.h"

namespace tvp
{
/** Protección de salida: transparente por debajo de -2 dBFS y curva suave
    que nunca supera -0,1 dBFS. Limita picos de muestra, no "true peak". */
class SafetyClipper : public AudioModule
{
public:
    static constexpr float knee    = 0.794328f;  // -2 dBFS
    static constexpr float ceiling = 0.988553f;  // -0,1 dBFS

    static float shape (float x) noexcept
    {
        const float a = std::abs (x);
        if (a <= knee)
            return x;
        constexpr float range = ceiling - knee;
        return std::copysign (knee + range * std::tanh ((a - knee) / range), x);
    }

    void setEnabled (bool on) noexcept { amount.setTargetValue (on ? 1.0f : 0.0f); }

    void prepare (double sampleRate, int, int) override { amount.reset (sampleRate, 0.01); reset(); }
    void reset() override { amount.setCurrentAndTargetValue (amount.getTargetValue()); }

    void process (juce::AudioBuffer<float>& buffer) noexcept override
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float wet = amount.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            {
                float& s = buffer.getWritePointer (ch)[i];
                s += wet * (shape (s) - s);
            }
        }
    }

private:
    juce::SmoothedValue<float> amount { 1.0f };
};
}
