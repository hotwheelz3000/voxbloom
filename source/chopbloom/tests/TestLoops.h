// ChopBloom tests - synthetic loops used only by the test runner (not shipped in the plugin)
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <functional>

namespace cb::demo
{
struct Info { const char* name; double bpm; int bars; };

inline const Info loops[] = {
    { "Dusty Boom Bap", 90, 2 },   { "Trap Hats", 140, 2 },     { "House Groove", 124, 2 },
    { "Rolling Break", 170, 2 },   { "Velvet Keys Fm", 85, 2 }, { "Pluck Arp Am", 120, 2 },
    { "Sub Bass Gm", 140, 2 },     { "Glass Pad C", 100, 2 },   { "Glitch Perc", 128, 2 },
    { "Soul Keys Eb", 92, 2 },     { "Lofi Drums", 80, 2 },     { "Garage Shuffle", 132, 2 },
};
constexpr int count = (int) (sizeof (loops) / sizeof (loops[0]));
constexpr double rate = 44100.0;

namespace detail
{
    constexpr double pi = 3.14159265358979323846;
    inline double mtof (double n) { return 440.0 * std::pow (2.0, (n - 69.0) / 12.0); }

    struct Writer
    {
        juce::AudioBuffer<float>& b;
        void add (double startSec, double durSec, float pan, const std::function<float (double)>& fn)
        {
            const int s0 = (int) (startSec * rate), n = (int) (durSec * rate);
            const float gl = std::cos ((pan + 1.0f) * 0.25f * (float) pi), gr = std::sin ((pan + 1.0f) * 0.25f * (float) pi);
            for (int i = 0; i < n; ++i)
            {
                const int p = s0 + i;
                if (p < 0 || p >= b.getNumSamples()) continue;
                const float x = fn (i / rate);
                b.addSample (0, p, x * gl * 1.41f);
                b.addSample (1, p, x * gr * 1.41f);
            }
        }
    };

    inline std::function<float (double)> kick (float tone = 1.0f, float len = 0.45f)
    {
        auto ph = std::make_shared<double> (0.0);
        return [=] (double t) {
            *ph += 2 * pi * (42.0 + 120.0 * tone * std::exp (-t * 32.0)) / rate;
            return (float) (std::sin (*ph) * std::exp (-t * 3.0 / len) + 0.25 * std::exp (-t * 400.0));
        };
    }
    inline std::function<float (double)> noiseHit (int seed, double decay, double hp, float body = 0, double bodyHz = 190)
    {
        auto r = std::make_shared<juce::Random> ((juce::int64) seed);
        auto prev = std::make_shared<float> (0.0f), y = std::make_shared<float> (0.0f);
        return [=] (double t) {
            const float n = r->nextFloat() * 2.0f - 1.0f;
            *y = (float) hp * (*y + n - *prev); *prev = n;
            return (float) ((*y * (1 - body) + body * std::sin (2 * pi * bodyHz * t)) * std::exp (-t * decay));
        };
    }
    inline std::function<float (double)> tone (double hz, int kind, double decay)
    {
        // kind 0 e-piano, 1 pluck, 2 sub bass, 3 pad
        return [=] (double t) {
            const double w = 2 * pi * hz * t;
            switch (kind)
            {
                case 0: return (float) (std::sin (w + 1.2 * std::exp (-t * 6) * std::sin (w * 2)) * std::exp (-t * decay) * 0.5);
                case 1: { double s = 0; for (int h = 1; h <= 6; ++h) s += std::sin (w * h) / h * std::exp (-t * decay * h * 0.6); return (float) (s * 0.4); }
                case 2: return (float) ((std::sin (w) + 0.25 * std::sin (2 * w + 0.3)) * std::exp (-t * decay) * 0.7);
                default:
                {
                    double s = 0;
                    for (double d : { -0.07, 0.0, 0.06 }) { const double ww = w * (1 + d * 0.01); s += std::sin (ww) + 0.3 * std::sin (2 * ww) + 0.15 * std::sin (3 * ww); }
                    const double env = juce::jmin (1.0, t * 4.0) * std::exp (-t * decay);
                    return (float) (s * env * 0.12);
                }
            }
        };
    }
}

// Returns a stereo loop at 44.1 kHz. Each pattern is original.
inline juce::AudioBuffer<float> make (int id)
{
    using namespace detail;
    id = juce::jlimit (0, count - 1, id);
    const auto& info = loops[id];
    const double beat = 60.0 / info.bpm, six = beat / 4;
    juce::AudioBuffer<float> b (2, (int) std::round (info.bars * 4 * beat * rate));
    b.clear();
    Writer w { b };
    auto steps = [&] (const char* pat, const std::function<void (double)>& hit) {
        for (int bar = 0; bar < info.bars; ++bar)
            for (int i = 0; pat[i] != 0 && i < 16; ++i)
                if (pat[i] != '.') hit ((bar * 16 + i) * six);
    };
    auto chord = [&] (double at, std::initializer_list<int> notes, int kind, double dur, double decay, float level) {
        int k = 0;
        for (int n : notes) { auto f = tone (mtof (n), kind, decay); w.add (at, dur, (k++ % 2 ? 0.25f : -0.25f), [=] (double t) { return f (t) * level; }); }
    };
    switch (id)
    {
        case 0: // boom bap
            steps ("x.....x...x.....", [&] (double t) { w.add (t, 0.5, 0, kick (0.9f)); });
            steps ("....x.......x...", [&] (double t) { w.add (t, 0.35, 0.05f, noiseHit (3, 16, 0.6, 0.35f)); });
            steps ("x.x.x.x.x.x.x.xx", [&] (double t) { w.add (t, 0.08, 0.3f, [f = noiseHit (7, 70, 0.9)] (double x) { return f (x) * 0.3f; }); });
            break;
        case 1: // trap
            steps ("x......x..x.....", [&] (double t) { w.add (t, 0.9, 0, kick (0.7f, 0.9f)); });
            steps ("........x.......", [&] (double t) { w.add (t, 0.3, 0, noiseHit (5, 20, 0.7, 0.2f, 220)); });
            for (int i = 0; i < 32 * info.bars / 2; ++i)
            {
                const double t = i * six / 2 * 2;
                w.add (t, 0.05, 0.35f, [f = noiseHit (11 + i, 120, 0.95)] (double x) { return f (x) * 0.22f; });
                if (i % 8 == 7) for (int r = 1; r < 3; ++r)
                    w.add (t + r * six / 3, 0.04, 0.35f, [f = noiseHit (40 + r, 120, 0.95)] (double x) { return f (x) * 0.18f; });
            }
            break;
        case 2: // house
            steps ("x...x...x...x...", [&] (double t) { w.add (t, 0.35, 0, kick (1.0f, 0.3f)); });
            steps ("....x.......x...", [&] (double t) { w.add (t, 0.25, 0.1f, noiseHit (9, 22, 0.75, 0.1f)); });
            steps ("..x...x...x...x.", [&] (double t) { w.add (t, 0.12, -0.3f, [f = noiseHit (13, 30, 0.95)] (double x) { return f (x) * 0.25f; }); });
            break;
        case 3: // break
            steps ("x.x.......x.x...", [&] (double t) { w.add (t, 0.3, 0, kick (1.0f, 0.25f)); });
            steps ("....x..x.x..x..x", [&] (double t) { w.add (t, 0.2, 0.05f, noiseHit (17, 24, 0.6, 0.4f, 210)); });
            steps ("xxxxxxxxxxxxxxxx", [&] (double t) { w.add (t, 0.05, 0.25f, [f = noiseHit (19, 90, 0.9)] (double x) { return f (x) * 0.15f; }); });
            break;
        case 4: // Fm keys: Fm9, Dbmaj7, Abmaj7, Eb7
        {
            const std::initializer_list<int> c[4] = { { 53, 56, 60, 63, 67 }, { 49, 53, 56, 60 }, { 56, 60, 63, 67 }, { 51, 55, 58, 61 } };
            for (int i = 0; i < 4; ++i) chord (i * 2 * beat, c[i], 0, 2 * beat + 0.4, 1.2, 0.5f);
            break;
        }
        case 5: // Am arp
        {
            const int notes[] = { 57, 60, 64, 69, 72, 69, 64, 60, 53, 57, 60, 65, 69, 65, 60, 57 };
            for (int i = 0; i < 32; ++i) w.add (i * six, six * 2.5, (i % 2 ? 0.4f : -0.4f), [f = tone (mtof (notes[i % 16]), 1, 6.0)] (double t) { return f (t) * 0.5f; });
            break;
        }
        case 6: // Gm sub
        {
            const int notes[] = { 43, 0, 0, 43, 0, 0, 46, 0, 0, 0, 41, 0, 43, 0, 0, 0 };
            for (int i = 0; i < 32; ++i) if (notes[i % 16]) w.add (i * six, six * 3, 0, tone (mtof (notes[i % 16] - 12), 2, 2.5));
            break;
        }
        case 7: // C pad
        {
            const std::initializer_list<int> c[2] = { { 48, 55, 60, 64, 67 }, { 45, 52, 57, 60, 64 } };
            for (int i = 0; i < 2; ++i) chord (i * 4 * beat, c[i], 3, 4 * beat + 0.3, 0.3, 0.7f);
            break;
        }
        case 8: // glitch perc
            steps ("x..x..x...x..x..", [&] (double t) { w.add (t, 0.15, -0.5f, noiseHit (23, 40, 0.3, 0.6f, 600)); });
            steps ("..x...x.x...x..x", [&] (double t) { w.add (t, 0.1, 0.5f, noiseHit (29, 50, 0.95, 0.2f, 1800)); });
            steps ("x.......x.......", [&] (double t) { w.add (t, 0.25, 0, kick (1.3f, 0.2f)); });
            break;
        case 9: // Eb soul keys: Ebmaj9, Cm9, Abmaj7, Bb7
        {
            const std::initializer_list<int> c[4] = { { 51, 55, 58, 62, 65 }, { 48, 51, 55, 58, 62 }, { 44, 48, 51, 55 }, { 46, 50, 53, 56 } };
            for (int i = 0; i < 4; ++i)
            {
                chord (i * 2 * beat, c[i], 0, beat * 1.5, 2.0, 0.45f);
                chord (i * 2 * beat + beat * 1.5, c[i], 0, beat * 0.7, 3.0, 0.3f);
            }
            break;
        }
        case 10: // lofi
            steps ("x......xx.......", [&] (double t) { w.add (t, 0.5, 0, kick (0.8f, 0.5f)); });
            steps ("....x.......x...", [&] (double t) { w.add (t, 0.3, 0, noiseHit (31, 14, 0.5, 0.3f, 170)); });
            steps ("x.x.x.x.x.x.x.x.", [&] (double t) { w.add (t, 0.1, 0.2f, [f = noiseHit (37, 45, 0.85)] (double x) { return f (x) * 0.2f; }); });
            break;
        default: // garage
            steps ("x.....x...x.....", [&] (double t) { w.add (t, 0.35, 0, kick (1.0f, 0.3f)); });
            steps ("....x.......x...", [&] (double t) { w.add (t, 0.25, 0, noiseHit (41, 22, 0.7, 0.25f)); });
            steps ("..x..x.x..x..x.x", [&] (double t) { w.add (t, 0.07, 0.3f, [f = noiseHit (43, 70, 0.9)] (double x) { return f (x) * 0.25f; }); });
            break;
    }
    const float pk = b.getMagnitude (0, b.getNumSamples());
    if (pk > 0) b.applyGain (0.8f / pk);
    return b;
}
} // namespace cb::demo
