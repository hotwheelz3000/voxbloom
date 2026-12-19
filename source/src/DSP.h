// VoxBloom - DSP building blocks (original implementation)
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

namespace vb
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

// RBJ-cookbook biquad, transposed direct form II
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    inline float process (float x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }

    void lowShelf (double fs, double f, double gainDb, double slope = 0.8)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * f / fs;
        const double cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / 2 * std::sqrt ((A + 1 / A) * (1 / slope - 1) + 2);
        const double s = 2 * std::sqrt (A) * alpha;
        set (A * ((A + 1) - (A - 1) * cw + s), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - s),
             (A + 1) + (A - 1) * cw + s, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - s);
    }

    void highShelf (double fs, double f, double gainDb, double slope = 0.8)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * f / fs;
        const double cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / 2 * std::sqrt ((A + 1 / A) * (1 / slope - 1) + 2);
        const double s = 2 * std::sqrt (A) * alpha;
        set (A * ((A + 1) + (A - 1) * cw + s), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - s),
             (A + 1) - (A - 1) * cw + s, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - s);
    }

    void highPass (double fs, double f, double q = 0.7071)
    {
        const double w = 2 * kPi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2 * q);
        set ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
    }

    void lowPass (double fs, double f, double q = 0.7071)
    {
        const double w = 2 * kPi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2 * q);
        set ((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
    }

    void bandPass (double fs, double f, double q)
    {
        const double w = 2 * kPi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2 * q);
        set (alpha, 0, -alpha, 1 + alpha, -2 * cw, 1 - alpha);
    }
};

// One-pole envelope coefficient helper
inline float envCoeff (double fs, double ms) { return (float) std::exp (-1.0 / (std::max (ms, 0.01) * 0.001 * fs)); }

// Simple circular delay line with fractional (linear) reads
struct DelayLine
{
    std::vector<float> buf;
    int w = 0;

    void prepare (int maxSamples) { buf.assign ((size_t) std::max (maxSamples, 4), 0.0f); w = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }

    inline void push (float x) noexcept
    {
        buf[(size_t) w] = x;
        if (++w >= (int) buf.size()) w = 0;
    }

    // delay in samples (>= 1)
    inline float read (float d) const noexcept
    {
        const int n = (int) buf.size();
        d = std::clamp (d, 1.0f, (float) (n - 2));
        float rp = (float) w - d;
        while (rp < 0) rp += (float) n;
        const int i0 = (int) rp;
        const int i1 = (i0 + 1) % n;
        const float fr = rp - (float) i0;
        return buf[(size_t) i0] + fr * (buf[(size_t) i1] - buf[(size_t) i0]);
    }
};

// Feed-forward compressor with soft knee, stereo-linked detector
struct Compressor
{
    float env = 0, attC = 0, relC = 0, thresh = 0, ratio = 1, knee = 6, makeup = 1, lastGrDb = 0;

    void reset() { env = 0; lastGrDb = 0; }

    void configure (double fs, float amount01, int mode)
    {
        // mode 0 Push (fast, bright), 1 Spank (punchy), 2 Roll (smooth, slow)
        static const float att[] = { 1.0f, 6.0f, 18.0f };
        static const float rel[] = { 70.0f, 140.0f, 320.0f };
        static const float kn[]  = { 4.0f, 6.0f, 12.0f };
        static const float rmax[] = { 6.0f, 8.0f, 4.0f };
        attC = envCoeff (fs, att[mode]);
        relC = envCoeff (fs, rel[mode]);
        knee = kn[mode];
        thresh = -30.0f * amount01;
        ratio = 1.0f + (rmax[mode] - 1.0f) * amount01;
        // partial auto make-up so the fader feels like "more squeeze", not just "quieter"
        makeup = dbToGain (-thresh * (1.0f - 1.0f / ratio) * 0.55f);
    }

    inline float computeGain (float detector) noexcept
    {
        const float a = std::abs (detector);
        env = a > env ? attC * env + (1 - attC) * a : relC * env + (1 - relC) * a;
        const float x = gainToDb (env);
        const float over = x - thresh;
        float grDb = 0;
        if (ratio > 1.0001f)
        {
            if (2 * over < -knee) grDb = 0;
            else if (2 * std::abs (over) <= knee) grDb = (1 / ratio - 1) * (over + knee / 2) * (over + knee / 2) / (2 * knee);
            else grDb = (1 / ratio - 1) * over;
        }
        lastGrDb = grDb;
        return dbToGain (grDb) * makeup;
    }
};
} // namespace vb
