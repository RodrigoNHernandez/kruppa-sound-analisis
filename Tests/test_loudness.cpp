// Pruebas del motor de análisis (sin JUCE).
// Señales equivalentes a los casos de EBU Tech 3341 / 3342 y a BS.1770.
#include "../Source/Analysis/LoudnessMeter.h"

#include <cmath>
#include <cstdio>
#include <vector>

static int failures = 0;

#define CHECK_NEAR(name, value, expected, tol)                                              \
    do {                                                                                    \
        const double v_ = (value), e_ = (expected);                                         \
        const bool ok_ = std::fabs (v_ - e_) <= (tol);                                      \
        std::printf ("[%s] %-52s = %8.3f  (esperado %8.3f ± %.2f)\n",                       \
                     ok_ ? " OK " : "FAIL", name, v_, e_, (double) (tol));                  \
        if (! ok_) ++failures;                                                              \
    } while (0)

static constexpr double kFs = 48000.0;
static constexpr double kPi = 3.14159265358979323846;

struct Segment { double seconds; double levelDb; };

// Seno de 1 kHz idéntico en L y R. Con nivel de pico = X dBFS, el loudness es X LUFS.
static std::vector<float> makeSine (const std::vector<Segment>& segments, double freq = 1000.0, double phase = 0.0)
{
    std::vector<float> out;
    size_t n = 0;
    for (auto& s : segments)
    {
        const size_t count = (size_t) (s.seconds * kFs);
        const double amp = std::pow (10.0, s.levelDb / 20.0);
        for (size_t i = 0; i < count; ++i, ++n)
            out.push_back ((float) (amp * std::sin (2.0 * kPi * freq * (double) n / kFs + phase)));
    }
    return out;
}

static void run (ksa::LoudnessMeter& meter, const std::vector<float>& mono)
{
    const float* ch[2];
    const size_t chunk = 512;
    for (size_t pos = 0; pos < mono.size(); pos += chunk)
    {
        const int n = (int) std::min (chunk, mono.size() - pos);
        ch[0] = ch[1] = mono.data() + pos;
        meter.process (ch, n);
    }
}

int main()
{
    std::printf ("== Kruppa Sound Analisis: pruebas del motor de loudness ==\n\n");

    {   // Tech 3341 caso 1: seno -23 LUFS, 20 s
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 20.0, -23.0 } }));
        auto v = m.getValues();
        CHECK_NEAR ("Caso 1: Momentary (seno -23 dBFS)", v.momentary, -23.0, 0.1);
        CHECK_NEAR ("Caso 1: Short-term", v.shortTerm, -23.0, 0.1);
        CHECK_NEAR ("Caso 1: Integrated", v.integrated, -23.0, 0.1);
        CHECK_NEAR ("Caso 1: Sample peak (dBFS)", v.samplePeak, -23.0, 0.1);
    }
    {   // Tech 3341 caso 2: seno -33 LUFS
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 20.0, -33.0 } }));
        CHECK_NEAR ("Caso 2: Integrated (-33 dBFS)", m.getValues().integrated, -33.0, 0.1);
    }
    {   // Tech 3341 caso 3: 10 s a -36, 60 s a -23, 10 s a -36 -> -23 LUFS
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 10.0, -36.0 }, { 60.0, -23.0 }, { 10.0, -36.0 } }));
        CHECK_NEAR ("Caso 3: Integrated con gate relativo", m.getValues().integrated, -23.0, 0.1);
    }
    {   // Tech 3341 caso 4: -72 / -36 / -23 / -36 / -72 -> -23 LUFS (gate absoluto y relativo)
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 10.0, -72.0 }, { 10.0, -36.0 }, { 60.0, -23.0 }, { 10.0, -36.0 }, { 10.0, -72.0 } }));
        CHECK_NEAR ("Caso 4: Integrated con gate absoluto", m.getValues().integrated, -23.0, 0.1);
    }
    {   // Equivalente a Tech 3342: 20 s a -20 y 20 s a -30 -> LRA ~ 10 LU
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 20.0, -20.0 }, { 20.0, -30.0 } }));
        CHECK_NEAR ("LRA (-20 / -30 LUFS)", m.getValues().lra, 10.0, 1.0);
    }
    {   // Tono constante -> LRA = 0
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 40.0, -23.0 } }));
        CHECK_NEAR ("LRA (nivel constante)", m.getValues().lra, 0.0, 0.2);
    }
    {   // True Peak: seno a fs/4 con fase 45 deg -> muestras en +-0.707, pico real = 1.0
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 2.0, 0.0 } }, kFs / 4.0, kPi / 4.0));
        auto v = m.getValues();
        CHECK_NEAR ("True Peak: sample peak (dBFS)", v.samplePeak, -3.0, 0.1);
        CHECK_NEAR ("True Peak: dBTP (esperado ~0)", v.truePeak, 0.0, 0.3);
    }
    {   // RMS: seno de pico -20 dBFS -> RMS = -23 dBFS (estéreo idéntico)
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 5.0, -20.0 } }));
        CHECK_NEAR ("RMS (seno pico -20 dBFS)", m.getValues().rms, -23.0, 0.1);
    }
    {   // Reset
        ksa::LoudnessMeter m; m.prepare (kFs, 2);
        run (m, makeSine ({ { 5.0, -10.0 } }));
        m.requestReset();
        run (m, makeSine ({ { 1.0, -40.0 } }));
        CHECK_NEAR ("Reset: sample peak tras reiniciar", m.getValues().samplePeak, -40.0, 0.1);
    }
    {   // Otra frecuencia de muestreo (44.1 kHz) con los mismos criterios
        const double fs = 44100.0;
        ksa::LoudnessMeter m; m.prepare (fs, 2);
        std::vector<float> s;
        const double amp = std::pow (10.0, -23.0 / 20.0);
        for (size_t n = 0; n < (size_t) (20 * fs); ++n)
            s.push_back ((float) (amp * std::sin (2.0 * kPi * 1000.0 * (double) n / fs)));
        run (m, s);
        CHECK_NEAR ("44.1 kHz: Integrated", m.getValues().integrated, -23.0, 0.15);
    }

    std::printf ("\n%s (%d fallos)\n", failures == 0 ? "TODO OK" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
