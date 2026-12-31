#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace tvp
{
/** Cambio de tono TD-PSOLA: recorta granos de dos periodos sincronizados con la voz
    y los recoloca más juntos o separados. Conserva los formantes (el timbre).
    Latencia fija: dos periodos de la nota más grave del rango elegido. */
class PsolaShifter
{
public:
    void prepare (int numChannels, int largestPeriod)
    {
        int size = 1;
        while (size < largestPeriod * 8) size <<= 1;
        mask = size - 1;
        input.setSize (numChannels, size);
        output.setSize (numChannels, size);
        mono.assign ((size_t) size, 0.0f);
        weight.assign ((size_t) size, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        input.clear();
        output.clear();
        std::fill (mono.begin(), mono.end(), 0.0f);
        std::fill (weight.begin(), weight.end(), 0.0f);
        now = 0;
        marks.fill ({});
        newest = 0;
        nextSynthesis = 0.0;
    }

    void setMaxPeriod (int samples) noexcept
    {
        maxPeriod = samples;
        latency = 2 * samples + 16;
    }

    int getLatency() const noexcept { return latency; }

    /** Procesa una muestra por canal (in-place). period en muestras; ratio = salida/entrada. */
    void processSample (float* frame, int numChannels, float period, float ratio, bool voiced,
                        float formant = 1.0f) noexcept
    {
        const int w = (int) (now & mask);
        float sum = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            input.setSample (ch, w, frame[ch]);
            sum += frame[ch];
        }
        mono[(size_t) w] = sum / (float) numChannels;

        const int p = std::clamp ((int) std::lround (period), 16, maxPeriod);
        addAnalysisMark (p, std::clamp (period, 16.0f, (float) maxPeriod), voiced);
        addGrains (std::clamp (period, 16.0f, (float) maxPeriod), ratio, voiced, formant);

        const long long t = now - latency;
        const int r = (int) (t & mask);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float y = 0.0f;
            if (t >= 0)
                y = weight[(size_t) r] > 0.05f ? output.getSample (ch, r) / weight[(size_t) r]
                                               : input.getSample (ch, r);
            frame[ch] = y;
            output.setSample (ch, r, 0.0f);
        }
        weight[(size_t) r] = 0.0f;
        ++now;
    }

private:
    struct Mark { double position = 0.0; int period = 0; };   // posición con decimales

    float monoAt (double position) const noexcept
    {
        const auto i = (long long) std::floor (position);
        const float fraction = (float) (position - (double) i);
        const float a = mono[(size_t) (i & mask)], b = mono[(size_t) ((i + 1) & mask)];
        return a + fraction * (b - a);
    }

    void addAnalysisMark (int period, float exactPeriod, bool voiced) noexcept
    {
        const Mark last = marks[(size_t) newest];
        const bool align = voiced && last.period > 0;
        const double expected = last.position + (last.period > 0 ? (align ? (double) exactPeriod : (double) period) : 0.0);
        const int search = align ? period / 8 : 0;

        // El grano necesita un periodo de audio por delante de su centro.
        if ((double) now < expected + search + period + 2)
            return;

        double best = expected;
        if (search > 0)
        {
            // Alinear con el grano anterior buscando la máxima semejanza de forma de onda.
            const auto similarity = [&] (int offset)
            {
                float score = 0.0f;
                for (int i = -period / 2; i < period / 2; i += 2)
                    score += monoAt (expected + offset + i) * monoAt (last.position + i);
                return score;
            };

            int bestOffset = -search;
            float bestScore = -1.0e30f;
            for (int offset = -search; offset <= search; ++offset)
                if (const float score = similarity (offset); score > bestScore)
                {
                    bestScore = score;
                    bestOffset = offset;
                }

            // Ajuste por debajo de una muestra: sin él las notas agudas se desafinan.
            const float before = similarity (bestOffset - 1), after = similarity (bestOffset + 1);
            const float denominator = before - 2.0f * bestScore + after;
            const float shift = denominator < -1.0e-12f ? 0.5f * (before - after) / denominator : 0.0f;
            best = expected + bestOffset + std::clamp (shift, -0.5f, 0.5f);
        }

        newest = (newest + 1) % (int) marks.size();
        marks[(size_t) newest] = { best, period };
    }

    const Mark* latestMarkUpTo (long long position) const noexcept   // marca más reciente hasta ahí
    {
        for (int i = 0; i < (int) marks.size(); ++i)
        {
            const auto& m = marks[(size_t) ((newest - i + (int) marks.size()) % (int) marks.size())];
            if (m.period > 0 && m.position <= (double) position + 0.5)
                return &m;
        }
        return nullptr;
    }

    void addGrains (float period, float ratio, bool voiced, float formant) noexcept
    {
        const long long limit = now - latency + maxPeriod + 1;

        while ((long long) nextSynthesis <= limit)
        {
            auto centre = (long long) std::llround (nextSynthesis);
            // Sin cambio de tono se admite la marca que la alineación haya adelantado un poco.
            const bool unity = ! voiced || (std::abs (ratio - 1.0f) < 1.0e-4f && std::abs (formant - 1.0f) < 1.0e-4f);
            const Mark* m = latestMarkUpTo (centre + (unity ? maxPeriod / 8 + 1 : 0));

            if (m == nullptr || (double) now - m->position > (double) (latency + maxPeriod))
            {
                nextSynthesis += 64.0;
                continue;
            }

            const int half = m->period;
            // Sin cambio de tono, el grano vuelve a su sitio: reconstrucción exacta.
            const double base = unity ? std::floor (m->position + 0.5) : m->position;
            if (unity)
                centre = (long long) base;

            // factor != 1 remuestrea el grano y mueve los formantes (el timbre).
            // Se limita para que los granos sigan solapándose y no queden huecos.
            const float outStep = period / std::clamp (ratio, 0.5f, 2.0f);
            const float factor = unity ? 1.0f
                : std::clamp (std::min (formant, (float) half / (0.65f * outStep)), 0.5f, 2.0f);
            const int outHalf = unity ? half : std::max (8, (int) std::lround ((float) half / factor));

            const long long firstPending = now - latency;
            for (int i = -outHalf; i < outHalf; ++i)
            {
                const long long dst = centre + i;
                const double position = base + (double) i * factor;
                const auto src = (long long) std::floor (position);
                const float fraction = (float) (position - (double) src);
                if (dst < firstPending || dst < 0 || src < 0 || src + (fraction > 0.0f ? 1 : 0) > now)
                    continue;

                const float window = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) i / (float) outHalf);
                const int d = (int) (dst & mask);
                weight[(size_t) d] += window;
                for (int ch = 0; ch < input.getNumChannels(); ++ch)
                {
                    const float first = input.getSample (ch, (int) (src & mask));
                    const float second = input.getSample (ch, (int) ((src + 1) & mask));
                    output.addSample (ch, d, window * (first + fraction * (second - first)));
                }
            }

            // Periodo de salida = periodo y corrección del MISMO análisis, con decimales.
            const double step = (double) (unity ? (float) half : period) / (unity ? 1.0 : (double) std::clamp (ratio, 0.5f, 2.0f));
            // La posición de síntesis SIEMPRE debe avanzar.
            const double following = unity ? base + half : nextSynthesis + step;
            nextSynthesis = following > nextSynthesis + 8.0 ? following : nextSynthesis + step;
        }
    }

    juce::AudioBuffer<float> input, output;
    std::vector<float> mono, weight;
    std::array<Mark, 64> marks {};
    int newest = 0, mask = 0, maxPeriod = 480, latency = 976;
    long long now = 0;
    double nextSynthesis = 0.0;
};
}
