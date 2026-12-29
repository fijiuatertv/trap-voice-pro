#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace tvp
{
/** Detector de tono YIN (de Cheveigné y Kawahara, 2002).
    Trabaja sobre la señal filtrada y diezmada a unos 24 kHz para ahorrar CPU. */
class PitchDetector
{
public:
    static constexpr double lowestHz = 70.0, highestHz = 1000.0;

    void prepare (double sampleRate)
    {
        factor = std::max (1, (int) std::lround (sampleRate / 24000.0));
        rate = sampleRate / factor;
        maxTau = (int) std::ceil (rate / lowestHz);
        history.assign ((size_t) (maxTau * 2), 0.0f);
        frame.assign (history.size(), 0.0f);
        diff.assign ((size_t) maxTau + 1, 0.0f);
        // Paso bajo a 2 kHz: quita soplido y sibilancia que confunden al detector.
        coefficient = (float) (1.0 - std::exp (-2.0 * 3.141592653589793 * 2000.0 / sampleRate));
        reset();
    }

    void reset()
    {
        std::fill (history.begin(), history.end(), 0.0f);
        lp1 = lp2 = 0.0f;
        write = counter = 0;
    }

    void push (float x) noexcept
    {
        lp1 += coefficient * (x - lp1);
        lp2 += coefficient * (lp1 - lp2);
        if (++counter >= factor)
        {
            counter = 0;
            history[(size_t) write] = lp2;
            write = (write + 1) % (int) history.size();
        }
    }

    /** Frecuencia fundamental en Hz, o 0 si no hay voz afinable (silencio, ruido, consonantes). */
    float detect() noexcept
    {
        const int size = (int) history.size();
        float energy = 0.0f;
        for (int i = 0; i < size; ++i)
        {
            frame[(size_t) i] = history[(size_t) ((write + i) % size)];
            energy += frame[(size_t) i] * frame[(size_t) i];
        }

        if (energy / (float) size < 1.0e-6f)   // por debajo de -60 dB RMS
            return 0.0f;

        const int window = size - maxTau;
        const int minTau = std::max (2, (int) (rate / highestHz));
        float running = 0.0f;
        diff[0] = 1.0f;

        for (int tau = 1; tau <= maxTau; ++tau)
        {
            float sum = 0.0f;
            for (int i = 0; i < window; ++i)
            {
                // Se compara el audio más reciente para que el análisis llegue con poco retraso.
                const float d = frame[(size_t) (maxTau + i)] - frame[(size_t) (maxTau + i - tau)];
                sum += d * d;
            }
            running += sum;
            diff[(size_t) tau] = running > 0.0f ? sum * (float) tau / running : 1.0f;
        }

        for (int tau = minTau; tau < maxTau; ++tau)
        {
            if (diff[(size_t) tau] >= 0.15f)
                continue;

            while (tau + 1 < maxTau && diff[(size_t) tau + 1] < diff[(size_t) tau])
                ++tau;

            // Interpolación parabólica para una precisión de pocos cents.
            const float a = diff[(size_t) tau - 1], b = diff[(size_t) tau], c = diff[(size_t) tau + 1];
            const float denominator = a - 2.0f * b + c;
            const float shift = std::abs (denominator) > 1.0e-12f ? 0.5f * (a - c) / denominator : 0.0f;
            return (float) (rate / (tau + std::clamp (shift, -1.0f, 1.0f)));
        }

        return 0.0f;
    }

private:
    std::vector<float> history, frame, diff;
    double rate = 24000.0;
    int factor = 2, maxTau = 343, write = 0, counter = 0;
    float lp1 = 0.0f, lp2 = 0.0f, coefficient = 0.4f;
};
}
