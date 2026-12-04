#pragma once
// True Peak con sobremuestreo 4x (BS.1770 Anexo 2), FIR polifásico
// diseñado con ventana Kaiser. Sin dependencias de JUCE.
#include <array>
#include <cmath>
#include <algorithm>

namespace ksa
{
class TruePeakDetector
{
public:
    TruePeakDetector() { designFilter(); reset(); }

    void reset() noexcept
    {
        history.fill (0.0f);
        pos = 0;
        peak = 0.0f;
    }

    // Procesa una muestra y devuelve el pico (lineal) entre las muestras interpoladas.
    inline float process (float x) noexcept
    {
        history[(size_t) pos] = x;
        float localMax = std::fabs (x);

        for (int phase = 0; phase < Oversampling; ++phase)
        {
            double acc = 0.0;
            int idx = pos;
            for (int t = 0; t < TapsPerPhase; ++t)
            {
                acc += coeffs[(size_t) (t * Oversampling + phase)] * (double) history[(size_t) idx];
                if (--idx < 0) idx = TapsPerPhase - 1;
            }
            localMax = std::max (localMax, (float) std::fabs (acc));
        }

        if (++pos >= TapsPerPhase) pos = 0;
        peak = std::max (peak, localMax);
        return localMax;
    }

    float getPeak() const noexcept { return peak; }
    void resetPeak() noexcept { peak = 0.0f; }

private:
    static constexpr int Oversampling = 4;
    static constexpr int TapsPerPhase = 16;
    static constexpr int NumTaps = Oversampling * TapsPerPhase;

    static double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 50; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    }

    void designFilter()
    {
        const double pi = 3.14159265358979323846;
        const double beta = 9.0;
        const double centre = (NumTaps - 1) / 2.0;
        std::array<double, NumTaps> h {};
        for (int n = 0; n < NumTaps; ++n)
        {
            const double x = (n - centre) / Oversampling;
            const double sinc = std::fabs (x) < 1e-12 ? 1.0 : std::sin (pi * x) / (pi * x);
            const double r = (n - centre) / centre;
            const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
            h[(size_t) n] = sinc * w;
        }
        // Normalizar cada fase a ganancia DC = 1
        for (int phase = 0; phase < Oversampling; ++phase)
        {
            double s = 0.0;
            for (int t = 0; t < TapsPerPhase; ++t) s += h[(size_t) (t * Oversampling + phase)];
            for (int t = 0; t < TapsPerPhase; ++t)
                coeffs[(size_t) (t * Oversampling + phase)] = h[(size_t) (t * Oversampling + phase)] / s;
        }
    }

    std::array<double, NumTaps> coeffs {};
    std::array<float, TapsPerPhase> history {};
    int pos = 0;
    float peak = 0.0f;
};
} // namespace ksa
