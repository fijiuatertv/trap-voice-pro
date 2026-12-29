#include "PluginProcessor.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <new>

// Contador de reservas de memoria para vigilar el hilo de audio.
// thread_local: solo cuenta el hilo que procesa audio, no los hilos internos de JUCE.
static thread_local bool countAllocations = false;
static std::atomic<int> allocations { 0 };

void* operator new (std::size_t size)
{
    if (countAllocations) ++allocations;
    if (auto* p = std::malloc (size > 0 ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

static int failures = 0;
static void check (bool ok, const char* name)
{
    std::printf ("[%s] %s\n", ok ? " OK " : "FALLO", name);
    if (! ok) ++failures;
}

static void setParam (TrapVoiceProAudioProcessor& p, const char* id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

static void fillSine (juce::AudioBuffer<float>& b, float amplitude)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / 48000.0));
}

// Prepara un procesador nuevo, procesa una senoidal y devuelve el resultado.
static juce::AudioBuffer<float> run (TrapVoiceProAudioProcessor& p, float amplitude, int numSamples = 512)
{
    juce::AudioBuffer<float> b (2, numSamples);
    juce::MidiBuffer midi;
    fillSine (b, amplitude);
    p.prepareToPlay (48000.0, 512);
    p.processBlock (b, midi);
    return b;
}

// --- Utilidades de autotune: voz sintética (fundamental + armónicos) ---
using Signal = std::vector<float>;

static Signal voice (double sr, double seconds, double hz, double vibratoCents = 0.0)
{
    Signal s ((size_t) (sr * seconds));
    double phase = 0.0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double cents = vibratoCents * std::sin (juce::MathConstants<double>::twoPi * 5.5 * (double) i / sr);
        phase += juce::MathConstants<double>::twoPi * hz * std::pow (2.0, cents / 1200.0) / sr;
        s[i] = (float) (0.3 * std::sin (phase) + 0.15 * std::sin (2 * phase) + 0.1 * std::sin (3 * phase));
    }
    return s;
}

// Medidor independiente del detector del plugin: máximo de autocorrelación normalizada.
static double measureHz (const Signal& s, double sr, size_t start, size_t window = 4096)
{
    const int lo = (int) (sr / 600.0), hi = (int) (sr / 75.0);
    std::vector<double> r ((size_t) hi + 2, 0.0);
    double best = 0.0;
    for (int tau = lo; tau <= hi + 1; ++tau)
    {
        double xy = 0, xx = 0, yy = 0;
        for (size_t i = start; i < start + window; ++i)
        {
            xy += (double) s[i] * s[i + (size_t) tau];
            xx += (double) s[i] * s[i];
            yy += (double) s[i + (size_t) tau] * s[i + (size_t) tau];
        }
        r[(size_t) tau] = xy / std::sqrt (xx * yy + 1.0e-20);
        if (tau <= hi) best = std::max (best, r[(size_t) tau]);
    }
    for (int tau = lo + 1; tau <= hi; ++tau)
        if (r[(size_t) tau] > 0.95 * best && r[(size_t) tau] >= r[(size_t) tau - 1] && r[(size_t) tau] >= r[(size_t) tau + 1])
        {
            const double a = r[(size_t) tau - 1], b = r[(size_t) tau], c = r[(size_t) tau + 1];
            return sr / (tau + 0.5 * (a - c) / (a - 2 * b + c));
        }
    return 0.0;
}

static double centsBetween (double a, double b) { return 1200.0 * std::log2 (a / b); }

// Pasa una señal por el plugin en bloques y devuelve el canal izquierdo.
static Signal render (TrapVoiceProAudioProcessor& p, const Signal& in, double sr = 48000.0, int block = 256)
{
    p.prepareToPlay (sr, block);
    Signal out (in.size());
    juce::AudioBuffer<float> b (2, block);
    juce::MidiBuffer midi;
    for (size_t start = 0; start < in.size(); start += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, in.size() - start);
        b.setSize (2, n, false, false, true);
        for (int ch = 0; ch < 2; ++ch)
            b.copyFrom (ch, 0, in.data() + start, n);
        p.processBlock (b, midi);
        std::copy (b.getReadPointer (0), b.getReadPointer (0) + n, out.begin() + (long) start);
    }
    return out;
}

static float alignedError (const Signal& in, const Signal& out, int latency)
{
    float e = 0.0f;
    for (size_t i = (size_t) latency + 4000; i < in.size(); ++i)
        e = std::max (e, std::abs (out[i] - in[i - (size_t) latency]));
    return e;
}

static void autoTuneTests()
{
    namespace id = tvp::params;

    for (const double sr : { 44100.0, 48000.0, 96000.0 })
    {
        double worst = 0.0;
        for (const double hz : { 82.4, 130.8, 225.0, 392.0, 698.5 })
        {
            tvp::PitchDetector d;
            d.prepare (sr);
            for (float x : voice (sr, 0.2, hz)) d.push (x);
            const float found = d.detect();
            worst = std::max (worst, found > 0 ? std::abs (centsBetween (found, hz)) : 9999.0);
        }
        std::printf ("       peor error del detector a %.0f Hz: %.1f cents\n", sr, worst);
        check (worst < 8.0, "Detector de tono: error menor de 8 cents");
    }

    for (const double sr : { 44100.0, 48000.0, 96000.0 })
        for (const double hz : { 113.0, 225.0, 452.0 })
        {
            TrapVoiceProAudioProcessor p;
            setParam (p, id::speed, 0.0f);
            setParam (p, id::transition, 0.0f);
            const auto out = render (p, voice (sr, 1.0, hz), sr);
            const double expected = 440.0 * std::pow (2.0, std::round (69.0 + 12.0 * std::log2 (hz / 440.0)) / 12.0 - 69.0 / 12.0);
            const double got = measureHz (out, sr, out.size() / 2);
            std::printf ("       %.0f Hz: entra %.1f, objetivo %.1f, sale %.1f (%+.1f cents)\n", sr, hz, expected, got, centsBetween (got, expected));
            check (std::abs (centsBetween (got, expected)) < 6.0, "Hard tune: la salida queda en la nota");
        }

    {
        // Fa# (370 Hz) no está en Do mayor: debe ir a Fa o Sol.
        TrapVoiceProAudioProcessor p;
        setParam (p, id::scale, 1.0f);
        setParam (p, id::speed, 0.0f);
        const auto out = render (p, voice (48000, 1.0, 374.0));
        const double got = measureHz (out, 48000, 24000);
        check (std::abs (centsBetween (got, 392.0)) < 6.0, "Escala mayor: evita las notas fuera de la tonalidad");

        setParam (p, id::scale, 3.0f);
        for (int i = 0; i < 12; ++i) setParam (p, id::notes[i], i == 9 ? 1.0f : 0.0f);
        check (std::abs (centsBetween (measureHz (render (p, voice (48000, 1.0, 400.0)), 48000, 24000), 440.0)) < 6.0,
               "Escala personalizada: solo la nota elegida");
    }
    {
        const auto in = voice (48000, 1.0, 225.0);
        for (const int voiceType : { 0, 1, 2 })
        {
            TrapVoiceProAudioProcessor p;
            setParam (p, id::range, (float) voiceType);
            setParam (p, id::tuneOn, 0.0f);
            const auto out = render (p, in);
            std::printf ("       tipo de voz %d: latencia %.1f ms\n", voiceType, p.getLatencySamples() / 48.0);
            check (alignedError (in, out, p.getLatencySamples()) < 1.0e-4f, "Autotune apagado: idéntico, con la latencia informada");
        }
        TrapVoiceProAudioProcessor p;
        setParam (p, id::mix, 0.0f);
        const auto out = render (p, in);
        check (alignedError (in, out, p.getLatencySamples()) < 1.0e-5f, "Dry/Wet al 0%: original alineada con la latencia");
    }
    {
        // Vibrato de +-60 cents: medir la variación de tono a la salida.
        const auto spread = [] (float amount)
        {
            TrapVoiceProAudioProcessor p;
            setParam (p, id::vibrato, amount);
            setParam (p, id::speed, 100.0f);
            const auto out = render (p, voice (48000, 2.0, 220.0, 60.0));
            double lo = 1.0e9, hi = -1.0e9;
            for (size_t at = 48000; at < 80000; at += 960)
            {
                const double c = centsBetween (measureHz (out, 48000, at, 1024), 220.0);
                lo = std::min (lo, c); hi = std::max (hi, c);
            }
            return hi - lo;
        };
        const double kept = spread (0.0f), removed = spread (100.0f);
        std::printf ("       vibrato a la salida: %.0f cents sin corregir, %.0f corrigiendo\n", kept, removed);
        check (removed < 0.5 * kept, "Corrección de vibrato");
    }
    {
        TrapVoiceProAudioProcessor p;
        Signal melody;
        const int notes[] { 60, 62, 64, 65, 67, 69, 71, 72, 67, 64, 60, 67, 60 };
        for (int n : notes)
        {
            const auto part = voice (48000, (n % 12 == 0 || n % 12 == 7) ? 0.8 : 0.35, 440.0 * std::pow (2.0, (n - 69) / 12.0));
            melody.insert (melody.end(), part.begin(), part.end());
        }
        render (p, melody);
        check (p.chain.autoTune.detectedKey.load() == 0 && ! p.chain.autoTune.detectedMinor.load(), "Detecta Do mayor");
    }
    {
        // Voz afinándose: sin saltos bruscos (clicks) en la salida.
        TrapVoiceProAudioProcessor p;
        setParam (p, id::speed, 0.0f);
        const auto out = render (p, voice (48000, 2.0, 227.0, 40.0));
        float jump = 0.0f;
        for (size_t i = 4000; i < out.size(); ++i) jump = std::max (jump, std::abs (out[i] - out[i - 1]));
        check (jump < 0.06f, "Sin clicks con corrección activa");

        juce::Random random (1);
        Signal noise (48000);
        for (size_t i = 0; i < noise.size(); ++i) noise[i] = i < 24000 ? random.nextFloat() * 0.4f - 0.2f : 0.0f;
        bool finite = true;
        for (float x : render (p, noise)) finite = finite && std::isfinite (x) && std::abs (x) <= 1.0f;
        check (finite, "Ruido y silencio: salida estable");

        juce::AudioBuffer<float> b (2, 256);
        juce::MidiBuffer midi;
        fillSine (b, 0.4f);
        p.prepareToPlay (48000, 256);
        allocations = 0;
        countAllocations = true;
        for (int i = 0; i < 400; ++i) p.processBlock (b, midi);
        countAllocations = false;
        check (allocations == 0, "Autotune sin reservas de memoria en el hilo de audio");

        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto in = voice (48000, 10.0, 180.0);
        render (p, in);
        const double load = (juce::Time::getMillisecondCounterHiRes() - start) / 100.0;
        std::printf ("       CPU: %.1f %% de un núcleo en tiempo real\n", load);
        check (load < 25.0, "Consumo de CPU razonable");
    }
}

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    juce::ScopedJuceInitialiser_GUI init;

    {
        TrapVoiceProAudioProcessor p;
        setParam (p, tvp::params::tuneOn, 0.0f);
        const auto in = voice (48000, 0.5, 220.0);
        const auto out = render (p, in);
        check (alignedError (in, out, p.getLatencySamples()) < 1.0e-4f, "Sin autotune y a 0 dB: transparente");
    }
    {
        TrapVoiceProAudioProcessor p;
        setParam (p, tvp::params::tuneOn, 0.0f);
        setParam (p, tvp::params::inputGain, -6.0f);
        const auto in = voice (48000, 0.5, 220.0);
        auto out = render (p, in);
        const float scale = juce::Decibels::decibelsToGain (6.0f);
        for (auto& x : out) x *= scale;
        check (alignedError (in, out, p.getLatencySamples()) < 1.0e-4f, "Entrada -6 dB");
    }
    {
        TrapVoiceProAudioProcessor p;
        setParam (p, tvp::params::outputGain, 24.0f);
        const auto loud = voice (48000, 0.5, 220.0);
        const auto peak = [] (const Signal& s) { float m = 0; for (float x : s) m = std::max (m, std::abs (x)); return m; };
        check (peak (render (p, loud)) <= tvp::SafetyClipper::ceiling + 1.0e-6f, "Protector: no supera -0,1 dBFS");
        setParam (p, tvp::params::protect, 0.0f);
        check (peak (render (p, loud)) > 1.0f, "Protector apagado: no limita");
    }
    {
        TrapVoiceProAudioProcessor p;
        setParam (p, tvp::params::outputGain, -12.0f);
        setParam (p, tvp::params::bypass, 1.0f);
        const auto in = voice (48000, 0.5, 227.0);
        const auto out = render (p, in);
        check (alignedError (in, out, p.getLatencySamples()) < 1.0e-6f, "Bypass devuelve la señal original");
    }
    {
        // Cambio brusco de parámetros sobre una señal continua: no debe haber saltos.
        TrapVoiceProAudioProcessor p;
        setParam (p, tvp::params::tuneOn, 0.0f);
        p.prepareToPlay (48000.0, 2048);
        juce::AudioBuffer<float> b (2, 2048);
        juce::MidiBuffer midi;
        const auto dc = [&b] { for (int ch = 0; ch < 2; ++ch) juce::FloatVectorOperations::fill (b.getWritePointer (ch), 0.5f, 2048); };
        dc(); p.processBlock (b, midi);
        float previous = b.getSample (0, 2047), jump = 0.0f;
        for (const bool bypass : { false, true, false })
        {
            setParam (p, tvp::params::outputGain, -24.0f);
            setParam (p, tvp::params::bypass, bypass ? 1.0f : 0.0f);
            dc(); p.processBlock (b, midi);
            for (int i = 0; i < 2048; ++i)
            {
                jump = juce::jmax (jump, std::abs (b.getSample (0, i) - previous));
                previous = b.getSample (0, i);
            }
        }
        check (jump < 0.002f, "Sin clicks al cambiar ganancia y bypass");
    }
    {
        TrapVoiceProAudioProcessor p;
        juce::AudioBuffer<float> b (2, 5000);
        juce::MidiBuffer midi;
        p.prepareToPlay (44100.0, 256);
        fillSine (b, 0.5f);
        b.setSample (0, 10, std::numeric_limits<float>::quiet_NaN());
        b.setSample (1, 20, std::numeric_limits<float>::infinity());

        countAllocations = true;
        p.processBlock (b, midi);
        countAllocations = false;

        check (std::isfinite (b.getMagnitude (0, 5000)) && std::abs (b.getSample (0, 10)) < 1.0e-9f, "NaN/infinito eliminados");
        check (allocations == 0, "Cero reservas de memoria en processBlock (bloque mayor de lo previsto)");
    }
    {
        TrapVoiceProAudioProcessor a, b;
        setParam (a, tvp::params::inputGain, 7.5f);
        setParam (a, tvp::params::protect, 0.0f);
        juce::MemoryBlock state;
        a.getStateInformation (state);
        b.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (b.apvts.getRawParameterValue (tvp::params::inputGain)->load() - 7.5f) < 0.01f
               && b.apvts.getRawParameterValue (tvp::params::protect)->load() < 0.5f, "Guardar y recuperar estado");
    }

    {
        struct Head : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (142.0); return p; }
        } head;
        TrapVoiceProAudioProcessor p;
        p.setPlayHead (&head);
        run (p, 0.5f);
        check (std::abs (p.hostBpm.load() - 142.0) < 1.0e-9, "Lee el tempo del proyecto");
    }

    autoTuneTests();

    // Opcional: captura de la interfaz (variable de entorno TVP_SNAPSHOT=archivo.png)
    if (const char* path = std::getenv ("TVP_SNAPSHOT"))
    {
        TrapVoiceProAudioProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File file (juce::String::fromUTF8 (path));
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (image, out);
    }

    std::printf ("\n%s (%d fallos)\n", failures == 0 ? "TODO CORRECTO" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
