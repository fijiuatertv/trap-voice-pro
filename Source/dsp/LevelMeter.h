#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

namespace tvp
{
/** Pico entre el hilo de audio (escribe) y la interfaz (lee), sin bloqueos. */
class LevelMeter
{
public:
    void push (const juce::AudioBuffer<float>& buffer) noexcept
    {
        const float p = buffer.getMagnitude (0, buffer.getNumSamples());
        float current = peak.load (std::memory_order_relaxed);
        while (p > current && ! peak.compare_exchange_weak (current, p, std::memory_order_relaxed)) {}
    }

    /** Devuelve el pico acumulado desde la última lectura. */
    float pop() noexcept { return peak.exchange (0.0f, std::memory_order_relaxed); }

private:
    std::atomic<float> peak { 0.0f };
};
}
