#pragma once
// Medidor de loudness según ITU-R BS.1770-4 / EBU R128 / EBU Tech 3342.
// Momentary (400 ms), Short-term (3 s), Integrated (gating -70 / -10 LU),
// LRA (gating -70 / -20 LU, percentiles 10-95), Sample Peak, True Peak y RMS.
// Seguro para el hilo de audio: sin asignaciones tras prepare().
// Sin dependencias de JUCE.
#include "KWeighting.h"
#include "TruePeak.h"

#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <vector>

namespace ksa
{
constexpr float kSilenceDb = -120.0f;

struct LoudnessValues
{
    float momentary   = kSilenceDb;  // LUFS
    float momentaryMax = kSilenceDb; // LUFS
    float shortTerm   = kSilenceDb;  // LUFS
    float shortTermMax = kSilenceDb; // LUFS
    float integrated  = kSilenceDb;  // LUFS
    float lra         = 0.0f;        // LU
    float rms         = kSilenceDb;  // dBFS (400 ms, sin ponderar)
    float samplePeak  = kSilenceDb;  // dBFS (máximo desde el último reset)
    float truePeak    = kSilenceDb;  // dBTP (máximo desde el último reset)
    float plr         = 0.0f;        // dB: True Peak máx - Integrated
};

class LoudnessMeter
{
public:
    static constexpr int MaxChannels = 2;

    void prepare (double newSampleRate, int newNumChannels)
    {
        sampleRate  = newSampleRate;
        numChannels = std::max (1, std::min (MaxChannels, newNumChannels));
        subBlockSize = (int) std::lround (0.1 * sampleRate);
        for (auto& f : filters) f.prepare (sampleRate);
        resetInternal();
    }

    // Se puede llamar desde cualquier hilo; se aplica en el siguiente process().
    void requestReset() noexcept { resetRequested.store (true); }

    // Hilo de audio
    void process (const float* const* channels, int numSamples) noexcept
    {
        if (resetRequested.exchange (false))
            resetInternal();

        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float x = channels[ch][i];
                const double y = filters[(size_t) ch].process ((double) x);
                weightedAcc += y * y;
                plainAcc    += (double) x * (double) x;

                const float ax = std::fabs (x);
                if (ax > samplePeakLin) samplePeakLin = ax;
                truePeakDetectors[(size_t) ch].process (x);
            }

            if (++subBlockPos >= subBlockSize)
            {
                finishSubBlock();
                subBlockPos = 0;
                weightedAcc = 0.0;
                plainAcc = 0.0;
            }
        }

        float tp = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            tp = std::max (tp, truePeakDetectors[(size_t) ch].getPeak());
        samplePeakOut.store (linToDb (samplePeakLin));
        truePeakOut.store (linToDb (tp));
    }

    // Cualquier hilo
    LoudnessValues getValues() const noexcept
    {
        LoudnessValues v;
        v.momentary    = momentaryOut.load();
        v.momentaryMax = momentaryMaxOut.load();
        v.shortTerm    = shortTermOut.load();
        v.shortTermMax = shortTermMaxOut.load();
        v.integrated   = integratedOut.load();
        v.lra          = lraOut.load();
        v.rms          = rmsOut.load();
        v.samplePeak   = samplePeakOut.load();
        v.truePeak     = truePeakOut.load();
        v.plr = (v.truePeak > kSilenceDb && v.integrated > kSilenceDb) ? v.truePeak - v.integrated : 0.0f;
        return v;
    }

private:
    static constexpr int MomentaryBlocks = 4;   // 400 ms
    static constexpr int ShortTermBlocks = 30;  // 3 s
    static constexpr double HistMin = -70.0;
    static constexpr double HistStep = 0.1;
    static constexpr int HistBins = 1000;       // -70 .. +30 LUFS

    struct Histogram
    {
        std::array<double, HistBins> energy {};
        std::array<int, HistBins> count {};
        void clear() { energy.fill (0.0); count.fill (0); }
    };

    static float linToDb (float lin) noexcept
    {
        return lin > 1.0e-6f ? 20.0f * std::log10 (lin) : kSilenceDb;
    }

    static double energyToLufs (double e) noexcept
    {
        return e > 0.0 ? -0.691 + 10.0 * std::log10 (e) : -1000.0;
    }

    static int binFor (double lufs) noexcept
    {
        int idx = (int) std::floor ((lufs - HistMin) / HistStep);
        return std::max (0, std::min (HistBins - 1, idx));
    }

    static double binCentre (int idx) noexcept { return HistMin + HistStep * (idx + 0.5); }

    void resetInternal() noexcept
    {
        for (auto& f : filters) f.reset();
        for (auto& t : truePeakDetectors) t.reset();
        weightedRing.fill (0.0);
        plainRing.fill (0.0);
        ringPos = 0;
        blocksSeen = 0;
        subBlockPos = 0;
        weightedAcc = plainAcc = 0.0;
        samplePeakLin = 0.0f;
        gatedHist.clear();
        lraHist.clear();
        momentaryMaxLufs = shortTermMaxLufs = kSilenceDb;

        momentaryOut = momentaryMaxOut = shortTermOut = shortTermMaxOut = kSilenceDb;
        integratedOut = kSilenceDb;
        rmsOut = kSilenceDb;
        samplePeakOut = truePeakOut = kSilenceDb;
        lraOut = 0.0f;
    }

    double meanOfLast (const std::array<double, ShortTermBlocks>& ring, int n) const noexcept
    {
        double s = 0.0;
        int idx = ringPos;
        for (int i = 0; i < n; ++i)
        {
            if (--idx < 0) idx = ShortTermBlocks - 1;
            s += ring[(size_t) idx];
        }
        return s / n;
    }

    void finishSubBlock() noexcept
    {
        weightedRing[(size_t) ringPos] = weightedAcc / subBlockSize;
        plainRing[(size_t) ringPos]    = plainAcc / subBlockSize / numChannels;
        if (++ringPos >= ShortTermBlocks) ringPos = 0;
        ++blocksSeen;

        if (blocksSeen >= MomentaryBlocks)
        {
            const double eM = meanOfLast (weightedRing, MomentaryBlocks);
            const double lM = energyToLufs (eM);
            const float momentary = lM > -200.0 ? (float) lM : kSilenceDb;
            momentaryOut.store (momentary);
            momentaryMaxLufs = std::max (momentaryMaxLufs, momentary);
            momentaryMaxOut.store (momentaryMaxLufs);

            const double ePlain = meanOfLast (plainRing, MomentaryBlocks);
            rmsOut.store (ePlain > 0.0 ? (float) (10.0 * std::log10 (ePlain)) : kSilenceDb);

            if (lM > HistMin)
            {
                const int b = binFor (lM);
                gatedHist.energy[(size_t) b] += eM;
                gatedHist.count[(size_t) b]++;
            }
            updateIntegrated();
        }

        if (blocksSeen >= ShortTermBlocks)
        {
            const double eS = meanOfLast (weightedRing, ShortTermBlocks);
            const double lS = energyToLufs (eS);
            const float st = lS > -200.0 ? (float) lS : kSilenceDb;
            shortTermOut.store (st);
            shortTermMaxLufs = std::max (shortTermMaxLufs, st);
            shortTermMaxOut.store (shortTermMaxLufs);

            if (lS > HistMin)
            {
                const int b = binFor (lS);
                lraHist.energy[(size_t) b] += eS;
                lraHist.count[(size_t) b]++;
            }
            updateLra();
        }
    }

    // Devuelve energía media y cantidad de bloques por encima de un umbral relativo.
    static void gatedMean (const Histogram& h, double relativeOffsetLu, double& meanEnergy, long long& total, int& firstBin) noexcept
    {
        double sumE = 0.0; long long n = 0;
        for (int i = 0; i < HistBins; ++i) { sumE += h.energy[(size_t) i]; n += h.count[(size_t) i]; }
        meanEnergy = 0.0; total = 0; firstBin = HistBins;
        if (n == 0) return;

        const double relThreshold = energyToLufs (sumE / (double) n) + relativeOffsetLu;
        int start = 0;
        while (start < HistBins && binCentre (start) < relThreshold) ++start;
        firstBin = start;

        double e = 0.0; long long c = 0;
        for (int i = start; i < HistBins; ++i) { e += h.energy[(size_t) i]; c += h.count[(size_t) i]; }
        total = c;
        meanEnergy = c > 0 ? e / (double) c : 0.0;
    }

    void updateIntegrated() noexcept
    {
        double meanE; long long total; int first;
        gatedMean (gatedHist, -10.0, meanE, total, first);
        integratedOut.store (total > 0 ? (float) energyToLufs (meanE) : kSilenceDb);
    }

    void updateLra() noexcept
    {
        double meanE; long long total; int first;
        gatedMean (lraHist, -20.0, meanE, total, first);
        if (total < 2) { lraOut.store (0.0f); return; }

        const long long rankLow  = (long long) std::llround (0.10 * (double) (total - 1));
        const long long rankHigh = (long long) std::llround (0.95 * (double) (total - 1));
        double low = 0.0, high = 0.0;
        long long cumulative = 0;
        bool gotLow = false;
        for (int i = first; i < HistBins; ++i)
        {
            cumulative += lraHist.count[(size_t) i];
            if (!gotLow && cumulative > rankLow) { low = binCentre (i); gotLow = true; }
            if (cumulative > rankHigh) { high = binCentre (i); break; }
        }
        lraOut.store ((float) std::max (0.0, high - low));
    }

    double sampleRate = 48000.0;
    int numChannels = 2;
    int subBlockSize = 4800;
    int subBlockPos = 0;

    std::array<KWeighting, MaxChannels> filters;
    std::array<TruePeakDetector, MaxChannels> truePeakDetectors;

    double weightedAcc = 0.0, plainAcc = 0.0;
    std::array<double, ShortTermBlocks> weightedRing {};
    std::array<double, ShortTermBlocks> plainRing {};
    int ringPos = 0;
    long long blocksSeen = 0;
    float samplePeakLin = 0.0f;
    float momentaryMaxLufs = kSilenceDb, shortTermMaxLufs = kSilenceDb;

    Histogram gatedHist, lraHist;

    std::atomic<bool> resetRequested { false };
    std::atomic<float> momentaryOut { kSilenceDb }, momentaryMaxOut { kSilenceDb };
    std::atomic<float> shortTermOut { kSilenceDb }, shortTermMaxOut { kSilenceDb };
    std::atomic<float> integratedOut { kSilenceDb }, lraOut { 0.0f };
    std::atomic<float> rmsOut { kSilenceDb }, samplePeakOut { kSilenceDb }, truePeakOut { kSilenceDb };
};
} // namespace ksa
