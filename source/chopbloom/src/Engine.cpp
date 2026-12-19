// ChopBloom - engine implementation
#include "Engine.h"
#include <algorithm>
#include <cmath>

namespace cb
{
juce::uint32 hash (juce::uint32 seed, juce::int64 k)
{
    juce::uint64 z = (juce::uint64) seed * 0x9E3779B97F4A7C15ull + (juce::uint64) k + 0x632BE59BD9B4E019ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return (juce::uint32) (z ^ (z >> 31));
}

int LoopSet::totalSlices() const
{
    int n = 0;
    for (auto& l : loops) if (l) n += l->numSlices();
    return n;
}

bool LoopSet::isEmpty() const
{
    for (auto& l : loops) if (l && l->length() > 0) return false;
    return true;
}

bool LoopSet::locate (int global, int& loop, int& slice) const
{
    if (global < 0) return false;
    for (int i = 0; i < maxLoops; ++i)
    {
        if (! loops[(size_t) i]) continue;
        const int n = loops[(size_t) i]->numSlices();
        if (global < n) { loop = i; slice = global; return true; }
        global -= n;
    }
    return false;
}

int LoopSet::globalIndex (int loop, int slice) const
{
    int n = 0;
    for (int i = 0; i < loop && i < maxLoops; ++i)
        if (loops[(size_t) i]) n += loops[(size_t) i]->numSlices();
    return n + slice;
}

// ======================================================================= analysis
namespace analysis
{
static float monoAt (const juce::AudioBuffer<float>& a, int i)
{
    return 0.5f * (a.getSample (0, i) + a.getSample (a.getNumChannels() > 1 ? 1 : 0, i));
}

int snapToZero (const juce::AudioBuffer<float>& a, int pos, int radius)
{
    const int n = a.getNumSamples();
    if (n < 2 || pos <= 0) return 0;
    pos = juce::jlimit (1, n - 1, pos);
    for (int d = 0; d <= radius; ++d)
        for (int p : { pos - d, pos + d })
            if (p >= 1 && p < n && (monoAt (a, p - 1) <= 0.0f) != (monoAt (a, p) <= 0.0f))
                return p;
    return pos;
}

static std::vector<int> tidy (const juce::AudioBuffer<float>& a, double sr, std::vector<int> pts)
{
    const int n = a.getNumSamples();
    const int minGap = (int) (sr * 0.03);
    for (auto& p : pts) p = snapToZero (a, p, (int) (sr * 0.001));
    pts.push_back (0);
    std::sort (pts.begin(), pts.end());
    std::vector<int> out;
    for (int p : pts)
    {
        if (p < 0 || p >= n) continue;
        if (out.empty()) { out.push_back (0); if (p == 0) continue; }
        if (p - out.back() >= minGap && n - p >= minGap) out.push_back (p);
    }
    if (out.empty()) out.push_back (0);
    if ((int) out.size() > maxSlices)
    {
        std::vector<int> kept;
        for (int i = 0; i < maxSlices; ++i) kept.push_back (out[(size_t) (i * (int) out.size() / maxSlices)]);
        out = kept;
    }
    return out;
}

static std::vector<int> equal (int length, int parts)
{
    std::vector<int> pts;
    parts = juce::jlimit (1, maxSlices, parts);
    for (int i = 0; i < parts; ++i) pts.push_back ((int) ((juce::int64) length * i / parts));
    return pts;
}

static std::vector<int> transients (const juce::AudioBuffer<float>& a, double sr, float sens)
{
    const int n = a.getNumSamples();
    const int hop = juce::jmax (64, (int) std::round (sr / 172.0)), win = hop * 2;
    const int frames = n / hop;
    std::vector<float> db ((size_t) juce::jmax (1, frames), -100.0f);
    float prev = 0, peakDb = -100;
    std::vector<float> emph ((size_t) n);
    for (int i = 0; i < n; ++i) { const float m = monoAt (a, i); emph[(size_t) i] = 0.5f * m + (m - prev); prev = m; }
    for (int f = 0; f < frames; ++f)
    {
        double e = 0;
        for (int i = f * hop; i < juce::jmin (n, f * hop + win); ++i) e += emph[(size_t) i] * emph[(size_t) i];
        db[(size_t) f] = (float) (10.0 * std::log10 (e / win + 1.0e-12));
        peakDb = juce::jmax (peakDb, db[(size_t) f]);
    }
    const float rise = juce::jmap (juce::jlimit (0.0f, 1.0f, sens), 15.0f, 3.0f);
    const int gap = juce::jmax (1, (int) (0.07 * sr / hop));
    std::vector<float> flux ((size_t) juce::jmax (1, frames), 0.0f);
    for (int f = 1; f < frames; ++f) flux[(size_t) f] = juce::jmax (0.0f, db[(size_t) f] - db[(size_t) (f - 1)]);
    std::vector<int> pts;
    int last = -gap;
    for (int f = 1; f < frames - 1; ++f)
    {
        const float x = flux[(size_t) f];
        if (x >= rise && x >= flux[(size_t) (f - 1)] && x >= flux[(size_t) (f + 1)]
            && db[(size_t) f] > peakDb - 45.0f && f - last >= gap)
        {
            // refine: first sample in the window that reaches 20% of its peak, minus 1 ms
            const int a0 = juce::jmax (0, f * hop - hop), a1 = juce::jmin (n, f * hop + win + hop);
            float local = 0;
            for (int i = a0; i < a1; ++i) local = juce::jmax (local, std::abs (monoAt (a, i)));
            int at = f * hop;
            for (int i = a0; i < a1; ++i) if (std::abs (monoAt (a, i)) >= 0.2f * local) { at = i; break; }
            pts.push_back (juce::jmax (0, at - (int) (sr * 0.001)));
            last = f;
        }
    }
    return pts;
}

static std::vector<int> loudness (const juce::AudioBuffer<float>& a, double sr, float sens)
{
    const int n = a.getNumSamples();
    const int hop = juce::jmax (32, (int) (sr / 100.0)), win = hop * 2;
    const int frames = n / hop;
    std::vector<float> db ((size_t) juce::jmax (1, frames), -100.0f);
    float peakDb = -100;
    for (int f = 0; f < frames; ++f)
    {
        double e = 0;
        for (int i = f * hop; i < juce::jmin (n, f * hop + win); ++i) { const float m = monoAt (a, i); e += m * m; }
        db[(size_t) f] = (float) (10.0 * std::log10 (e / win + 1.0e-12));
        peakDb = juce::jmax (peakDb, db[(size_t) f]);
    }
    const float gate = peakDb - juce::jmap (juce::jlimit (0.0f, 1.0f, sens), 30.0f, 8.0f);
    std::vector<int> pts;
    int below = 3;
    for (int f = 0; f < frames; ++f)
    {
        if (db[(size_t) f] < gate - 3.0f) ++below;
        else if (db[(size_t) f] >= gate)
        {
            if (below >= 3) pts.push_back (juce::jmax (0, f * hop - (int) (sr * 0.005)));
            below = 0;
        }
    }
    return pts;
}

std::vector<int> slice (const juce::AudioBuffer<float>& a, double sr, int mode, float sens, int count, int gridDiv, int beats)
{
    const int n = a.getNumSamples();
    if (n <= 0) return { 0 };
    switch (mode)
    {
        case transient: return tidy (a, sr, transients (a, sr, sens));
        case rms:       return tidy (a, sr, loudness (a, sr, sens));
        case grid:      return tidy (a, sr, equal (n, juce::jmax (1, (int) std::round (beats * gridDiv / 4.0))));
        default:        return tidy (a, sr, equal (n, count));
    }
}

void guessTempo (Loop& l)
{
    const double secs = l.length() / juce::jmax (1.0, l.sourceRate);
    if (secs <= 0.05) { l.bpm = 120; l.beats = 1; return; }
    // a number followed by "bpm" in the file name wins
    const auto lower = l.name.toLowerCase();
    const int at = lower.indexOf ("bpm");
    if (at > 0)
    {
        int s = at;
        while (s > 0 && (lower[s - 1] == ' ' || lower[s - 1] == '_' || lower[s - 1] == '-')) --s;
        int e = s;
        while (s > 0 && juce::CharacterFunctions::isDigit (lower[s - 1])) --s;
        const double v = lower.substring (s, e).getDoubleValue();
        if (v >= 50 && v <= 250)
        {
            l.bpm = v;
            l.beats = juce::jmax (1, (int) std::round (secs * v / 60.0));
            l.bpmFromName = true;
            return;
        }
    }
    double best = 1e9;
    for (int b : { 4, 8, 16, 32, 64, 2, 1, 12, 24, 3, 6 })
    {
        const double bpm = 60.0 * b / secs;
        if (bpm < 68 || bpm > 185) continue;
        const bool pow2 = b >= 4 && (b & (b - 1)) == 0;
        const double score = std::abs (std::log2 (bpm / 115.0)) + (pow2 ? 0.0 : 0.35);
        if (score < best) { best = score; l.bpm = bpm; l.beats = b; }
    }
    if (best > 1e8) { l.beats = juce::jmax (1, (int) std::round (secs * 2)); l.bpm = 60.0 * l.beats / secs; }
}

void detectKey (Loop& l)
{
    l.key = -1; l.minor = false;
    if (! l.original || l.length() < 1024) return;
    const auto& a = *l.original;
    const int factor = juce::jmax (1, (int) std::round (l.sourceRate / 11025.0));
    const double sr2 = l.sourceRate / factor;
    const int n2 = juce::jmin (a.getNumSamples() / factor, (int) (sr2 * 30));
    std::vector<float> m ((size_t) n2);
    for (int i = 0; i < n2; ++i)
    {
        float s = 0;
        for (int j = 0; j < factor; ++j) s += monoAt (a, i * factor + j);
        m[(size_t) i] = s / factor;
    }
    const int N = 4096, hop = 2048;
    double chroma[12] = {};
    for (int start = 0; start + N <= n2; start += hop)
        for (int note = 40; note <= 88; ++note)
        {
            const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            const double w = 2 * kPi * f / sr2, c = 2 * std::cos (w);
            double s1 = 0, s2 = 0;
            for (int i = 0; i < N; ++i)
            {
                const double win = 0.5 - 0.5 * std::cos (2 * kPi * i / (N - 1));
                const double s0 = m[(size_t) (start + i)] * win + c * s1 - s2;
                s2 = s1; s1 = s0;
            }
            chroma[note % 12] += std::sqrt (juce::jmax (0.0, s1 * s1 + s2 * s2 - c * s1 * s2));
        }
    double mean = 0, mx = 0;
    for (double v : chroma) { mean += v / 12; mx = juce::jmax (mx, v); }
    if (mean <= 1.0e-9 || mx / mean < 1.6) return; // no clear tonal centre
    static const double major[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double minorP[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    auto corr = [&] (const double* prof, int root)
    {
        double ma = 0, mb = 0;
        for (int i = 0; i < 12; ++i) { ma += chroma[(i + root) % 12] / 12; mb += prof[i] / 12; }
        double num = 0, da = 0, db = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double x = chroma[(i + root) % 12] - ma, y = prof[i] - mb;
            num += x * y; da += x * x; db += y * y;
        }
        return num / std::sqrt (da * db + 1.0e-12);
    };
    double best = -2;
    for (int r = 0; r < 12; ++r)
        for (int mi = 0; mi < 2; ++mi)
        {
            const double c = corr (mi ? minorP : major, r);
            if (c > best) { best = c; l.key = r; l.minor = mi == 1; }
        }
    if (best < 0.6) { l.key = -1; l.minor = false; }
}

void measureSlices (Loop& l)
{
    l.leads.assign ((size_t) l.numSlices(), 0);
    l.punch.assign ((size_t) l.numSlices(), 0.0f);
    if (! l.original) return;
    const auto& a = *l.original;
    const float k = 1.0f - std::exp (-2.0f * (float) kPi * 150.0f / (float) l.sourceRate); // low-pass for "kick-ness"
    for (int i = 0; i < l.numSlices(); ++i)
    {
        const int s0 = l.sliceStart (i), s1 = l.sliceEnd (i);
        float peak = 0;
        for (int p = s0; p < s1; ++p) peak = juce::jmax (peak, std::abs (monoAt (a, p)));
        int lead = 0;
        if (peak > 1.0e-4f)
            for (int p = s0; p < s1; ++p)
                if (std::abs (monoAt (a, p)) >= peak * 0.1f) { lead = juce::jmax (0, p - s0 - (int) (l.sourceRate * 0.001)); break; }
        l.leads[(size_t) i] = juce::jmin (lead, (s1 - s0) / 2);
        float lp = 0, energy = 0;
        const int end = juce::jmin (s1, s0 + lead + (int) (l.sourceRate * 0.06));
        for (int p = s0 + lead; p < end; ++p) { lp += k * (monoAt (a, p) - lp); energy += lp * lp; }
        l.punch[(size_t) i] = energy;
    }
}

void matchKeys (LoopSet& set, bool enabled, int chosen)
{
    int target = -1;
    if (chosen >= 0) target = (chosen % 12 + (chosen >= 12 ? 3 : 0)) % 12;
    else
        for (auto& l : set.loops)
            if (l && l->effectiveKey() >= 0) { target = (l->effectiveKey() + (l->effectiveMinor() ? 3 : 0)) % 12; break; }
    for (auto& l : set.loops)
    {
        if (! l) continue;
        float shift = 0;
        if (enabled && target >= 0 && l->effectiveKey() >= 0)
        {
            int d = (target - (l->effectiveKey() + (l->effectiveMinor() ? 3 : 0)) % 12 + 24) % 12;
            if (d > 5) d -= 12;
            shift = (float) d;
        }
        if (std::abs (shift - l->keyShift) > 0.01f)
        {
            auto copy = std::make_shared<Loop> (*l);
            copy->keyShift = shift;
            l = copy;
        }
    }
}

juce::String keyName (int key, bool minor)
{
    static const char* names[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    if (key < 0 || key > 11) return "No key";
    return juce::String (names[key]) + (minor ? "m" : "");
}
} // namespace analysis

// ======================================================================= engine
void Engine::prepare (double sampleRate, int blockSize)
{
    sr = sampleRate > 0 ? sampleRate : 44100.0;
    maxBlock = juce::jmax (16, blockSize);
    dry.setSize (2, maxBlock, false, true, false);
    crush.setSize (2, maxBlock, false, true, false);
    space.setSize (2, maxBlock, false, true, false);
    delayLine.setSize (2, (int) (sr * 4.0) + 8);
    reverb.setSampleRate (sr);
    for (auto* s : { &volume, &crushGain, &spaceGain }) s->reset (sr, 0.03);
    volume.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (prm.volumeDb));
    crushGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (prm.crushLevelDb));
    spaceGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (prm.spaceLevelDb));
    reset();
}

void Engine::reset()
{
    for (auto& v : voices) v.active = false;
    delayLine.clear();
    delayWrite = 0;
    reverb.reset();
    holdL = holdR = lpL = lpR = 0;
    holdCount = 0;
    internalPpq = 0;
    wasPlaying = false;
    currentStep = -1;
}

void Engine::setLoops (std::shared_ptr<const LoopSet> set)
{
    if (set == loops) return;
    // voices read the old audio for a few more milliseconds while they fade
    previous = loops;
    loops = std::move (set);
    for (auto& v : voices)
        if (v.active && v.release < 0) { v.release = 0; v.releaseLen = juce::jmax (8, (int) (sr * 0.002)); }
}

void Engine::audition (int loop, int slice) { auditionLoop = loop; auditionSlice = slice; }

void Engine::startVoice (int loop, int slice, int offset, double semis, bool reverse, int bus, float gain,
                         int lengthLimit, float fade, bool seq, int note, float fadeIn)
{
    juce::ignoreUnused (offset);
    if (! loops || loop < 0 || loop >= maxLoops) return;
    const auto& l = loops->loops[(size_t) loop];
    if (! l || l->numSlices() == 0 || l->length() < 2 || l->playLength() < 2) return;
    slice = juce::jlimit (0, l->numSlices() - 1, slice);
    Voice* v = nullptr;
    for (auto& x : voices) if (! x.active) { v = &x; break; }
    if (v == nullptr)
    {
        v = &voices[0];
        for (auto& x : voices) if (x.played > v->played) v = &x;
    }
    *v = Voice{};
    v->active = true;
    v->audio = l->audio.get();
    v->loop = loop;
    const int lead = seq && slice < (int) l->leads.size() ? (int) (l->leads[(size_t) slice] * prm.tight) : 0;
    v->start = juce::jlimit (0, l->playLength() - 2, l->toPlay (l->sliceStart (slice) + lead));
    v->end = juce::jlimit (v->start + 2, l->playLength(), l->toPlay (l->sliceEnd (slice)));
    v->rate = std::pow (2.0, semis / 12.0) * l->sourceRate / sr;
    v->reverse = reverse;
    v->pos = reverse ? (double) (v->end - 1) : (double) v->start;
    v->bus = juce::jlimit (0, 2, bus);
    v->gain = gain;
    v->seq = seq;
    v->note = note;
    const int natural = (int) ((v->end - v->start) / v->rate);
    v->length = juce::jmax (8, juce::jmin (natural, lengthLimit));
    v->fadeIn = juce::jmax (juce::jmin (v->length / 4, juce::jmax (16, (int) (sr * 0.0007))), (int) (fadeIn * v->length));
    v->fadeIn = juce::jmax (1, juce::jmin (v->fadeIn, v->length));
    v->fadeOut = juce::jmax (juce::jmin (v->length / 2, (int) (sr * 0.0015)), (int) (fade * v->length));
    v->fadeOut = juce::jmax (1, juce::jmin (v->fadeOut, v->length));
    lastLoop = loop;
}

void Engine::chokeSequencer (int)
{
    for (auto& v : voices)
        if (v.active && v.seq && v.release < 0) { v.release = 0; v.releaseLen = juce::jmax (8, (int) (sr * 0.003)); }
}

float Engine::trigPpq (juce::int64 k, int hit, int hits, juce::Random&, float nudgeDraw) const
{
    double t = (double) k * 0.25;
    if (k % 2 != 0) t += prm.swing * 0.125;
    t += nudgeDraw * prm.nudge * 0.08;
    t += hit * (0.25 / juce::jmax (1, hits));
    return (float) t;
}

void Engine::renderVoices (int from, int to)
{
    if (to <= from) return;
    for (auto& v : voices)
    {
        if (! v.active) continue;
        auto& bus = v.bus == 1 ? crush : v.bus == 2 ? space : dry;
        const auto& a = *v.audio;
        const int last = v.end - 1;
        float* outL = bus.getWritePointer (0);
        float* outR = bus.getWritePointer (1);
        const float* inL = a.getReadPointer (0);
        const float* inR = a.getReadPointer (a.getNumChannels() > 1 ? 1 : 0);
        for (int i = from; i < to; ++i)
        {
            const int remain = v.length - v.played;
            if (remain <= 0 || v.pos < v.start || v.pos > last || (v.release >= 0 && v.release >= v.releaseLen))
            {
                v.active = false;
                break;
            }
            float env = 1.0f;
            if (v.played < v.fadeIn) env *= (float) v.played / (float) v.fadeIn;
            if (remain < v.fadeOut) env *= (float) remain / (float) v.fadeOut;
            if (v.release >= 0) env *= 1.0f - (float) v.release / (float) v.releaseLen;
            const int i0 = (int) v.pos;
            const float f = (float) (v.pos - i0);
            auto at = [&] (const float* d, int idx) { return d[juce::jlimit (v.start, last, idx)]; };
            auto cubic = [&] (const float* d)
            {
                const float ym1 = at (d, i0 - 1), y0 = at (d, i0), y1 = at (d, i0 + 1), y2 = at (d, i0 + 2);
                const float c1 = 0.5f * (y1 - ym1);
                const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
                const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
                return ((c3 * f + c2) * f + c1) * f + y0;
            };
            const float g = env * v.gain;
            outL[i] += cubic (inL) * g;
            outR[i] += cubic (inR) * g;
            v.pos += v.reverse ? -v.rate : v.rate;
            ++v.played;
            if (v.release >= 0) ++v.release;
        }
        if (v.active && v.loop == lastLoop && v.audio != nullptr && a.getNumSamples() > 0)
            lastPos = (float) (v.pos / a.getNumSamples());
    }
}

void Engine::renderBuses (int n)
{
    // Crush: sample-rate reduction, bit depth, tone and a little drive
    const int holdN = 1 + (int) (prm.crushRate * prm.crushRate * 40.0f);
    const float levels = std::pow (2.0f, 15.0f - prm.crushBits * 13.0f);
    const float fc = 400.0f * std::pow (50.0f, prm.crushTone);
    const float a = 1.0f - std::exp (-2.0f * (float) kPi * juce::jmin (fc, (float) sr * 0.45f) / (float) sr);
    crushGain.setTargetValue (juce::Decibels::decibelsToGain (prm.crushLevelDb));
    float* cl = crush.getWritePointer (0);
    float* cr = crush.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        if (holdCount <= 0) { holdL = cl[i]; holdR = cr[i]; holdCount = holdN; }
        --holdCount;
        const float ql = std::round (holdL * levels) / levels, qr = std::round (holdR * levels) / levels;
        lpL += a * (ql - lpL);
        lpR += a * (qr - lpR);
        const float g = crushGain.getNextValue();
        cl[i] = std::tanh (lpL * 1.3f) * g;
        cr[i] = std::tanh (lpR * 1.3f) * g;
    }

    // Space: tempo-synced ping-pong delay into a reverb
    static const double divBeats[] = { 0.5, 0.75, 1.0, 1.5 };
    const double bpm = juce::jlimit (40.0, 300.0, (double) prm.bpm);
    const int dSamples = juce::jlimit (1, delayLine.getNumSamples() - 1,
                                       (int) (divBeats[juce::jlimit (0, 3, prm.delayDiv)] * 60.0 / bpm * sr));
    const int dl = delayLine.getNumSamples();
    float* dL = delayLine.getWritePointer (0);
    float* dR = delayLine.getWritePointer (1);
    float* sl = space.getWritePointer (0);
    float* sR = space.getWritePointer (1);
    const float fb = juce::jlimit (0.0f, 0.9f, prm.feedback);
    for (int i = 0; i < n; ++i)
    {
        const int r = (delayWrite - dSamples + dl) % dl;
        const float yl = dL[r], yr = dR[r];
        dL[delayWrite] = sl[i] + yr * fb;
        dR[delayWrite] = sR[i] * 0.6f + yl * fb;
        delayWrite = (delayWrite + 1) % dl;
        sl[i] += yl * 0.7f;
        sR[i] += yr * 0.7f;
    }
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.35f + 0.6f * prm.verb;
    rp.damping = 0.45f;
    rp.wetLevel = 0.55f * prm.verb;
    rp.dryLevel = 1.0f - 0.35f * prm.verb;
    rp.width = 1.0f;
    reverb.setParameters (rp);
    reverb.processStereo (sl, sR, n);
    spaceGain.setTargetValue (juce::Decibels::decibelsToGain (prm.spaceLevelDb));
    for (int i = 0; i < n; ++i) { const float g = spaceGain.getNextValue(); sl[i] *= g; sR[i] *= g; }
}

void Engine::process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const TimeInfo& time)
{
    const int total = out.getNumSamples();
    for (int done = 0; done < total;)
    {
        const int n = juce::jmin (maxBlock, total - done);
        dry.clear(); crush.clear(); space.clear();

        struct Ev { int offset; int kind; juce::int64 k; int hit; int note; float vel; }; // kind 0 seq, 1 on, 2 off
        Ev evs[256];
        int numEv = 0;
        for (const auto m : midi)
        {
            if (m.samplePosition < done || m.samplePosition >= done + n || numEv >= 200) continue;
            const auto msg = m.getMessage();
            if (msg.isNoteOn()) { evs[numEv++] = { m.samplePosition - done, 1, 0, 0, msg.getNoteNumber(), msg.getFloatVelocity() }; lastNote = msg.getNoteNumber(); }
            else if (msg.isNoteOff()) evs[numEv++] = { m.samplePosition - done, 2, 0, 0, msg.getNoteNumber(), 0 };
        }

        // sequencer: work out which hits fall inside this block
        bool active = false;
        double ppq0 = 0, bpm = prm.bpm;
        if (time.playing) { active = true; bpm = time.bpm; ppq0 = time.ppq + done * bpm / 60.0 / sr; }
        else if (prm.play)
        {
            if (! wasPlaying) internalPpq = 0;
            active = true; ppq0 = internalPpq;
        }
        wasPlaying = active && ! time.playing;
        bpm = juce::jlimit (20.0, 400.0, bpm);
        const double perSample = bpm / 60.0 / sr;
        const double ppq1 = ppq0 + n * perSample;
        if (active && ! time.playing) internalPpq = ppq1;
        const int len = juce::jlimit (1, maxSteps, prm.length);
        if (active && loops && ! loops->isEmpty())
        {
            currentStep = (int) (((juce::int64) std::floor (ppq0 * 4.0)) % len);
            if (currentStep < 0) currentStep += len;
            for (juce::int64 k = (juce::int64) std::floor (ppq0 * 4.0) - 1; k <= (juce::int64) std::floor (ppq1 * 4.0); ++k)
            {
                if (k < 0) continue;
                const auto& s = pattern.steps[(size_t) (k % len)];
                if (! s.on) continue;
                juce::Random rng ((juce::int64) hash (pattern.seed, k));
                const float chanceDraw = rng.nextFloat(), nudgeDraw = rng.nextFloat();
                if (chanceDraw > prm.chance) continue;
                const int hits = juce::jlimit (1, 4, s.ratchet);
                for (int h = 0; h < hits && numEv < 250; ++h)
                {
                    const double t = trigPpq (k, h, hits, rng, nudgeDraw);
                    if (t >= ppq0 && t < ppq1)
                        evs[numEv++] = { juce::jlimit (0, n - 1, (int) ((t - ppq0) / perSample)), 0, k, h, 0, 1 };
                }
            }
        }
        else if (! active) currentStep = -1;

        std::sort (evs, evs + numEv, [] (const Ev& x, const Ev& y) { return x.offset < y.offset; });

        if (auditionLoop >= 0)
        {
            startVoice (auditionLoop, auditionSlice, 0, 0, false, 0, 0.9f, 1 << 30, 0, false, -2);
            auditionLoop = -1;
        }

        int pos = 0;
        for (int e = 0; e < numEv; ++e)
        {
            renderVoices (pos, evs[e].offset);
            pos = evs[e].offset;
            const auto& ev = evs[e];
            if (ev.kind == 0)
            {
                const auto& s = pattern.steps[(size_t) (ev.k % len)];
                juce::Random rng ((juce::int64) hash (pattern.seed, ev.k));
                rng.nextFloat(); rng.nextFloat();
                const float pitchDraw = rng.nextFloat();
                const int pick = rng.nextInt (6);
                static const int jumps[] = { -12, -7, -5, 5, 7, 12 };
                double semis = s.pitch;
                if (pitchDraw < prm.randPitch) semis += jumps[pick];
                const int hits = juce::jlimit (1, 4, s.ratchet);
                const double stepLen = 0.25 / perSample;
                const int limit = prm.gate < 0.995f ? juce::jmax (64, (int) (stepLen / hits * prm.gate)) : (1 << 30);
                chokeSequencer (pos);
                startVoice (s.loop, s.slice, pos, semis, s.reverse, s.bus, 0.85f, limit, s.fade, true, -1, s.fadeIn);
            }
            else if (ev.kind == 1)
            {
                int l = 0, sl = 0;
                if (loops && loops->locate (ev.note - firstNote, l, sl))
                {
                    for (auto& v : voices) if (v.active && v.note == ev.note && v.release < 0) { v.release = 0; v.releaseLen = (int) (sr * 0.003); }
                    startVoice (l, sl, pos, 0, false, 0, 0.3f + 0.7f * ev.vel, 1 << 30, 0, false, ev.note);
                }
            }
            else
            {
                for (auto& v : voices)
                    if (v.active && v.note == ev.note && v.release < 0) { v.release = 0; v.releaseLen = juce::jmax (8, (int) (sr * 0.01)); }
            }
        }
        renderVoices (pos, n);
        renderBuses (n);

        volume.setTargetValue (juce::Decibels::decibelsToGain (prm.volumeDb));
        const int chans = out.getNumChannels();
        for (int i = 0; i < n; ++i)
        {
            const float g = volume.getNextValue();
            for (int c = 0; c < chans; ++c)
            {
                const int src = juce::jmin (c, 1);
                float x = (dry.getSample (src, i) + crush.getSample (src, i) + space.getSample (src, i)) * g;
                if (chans == 1) x = 0.5f * ((dry.getSample (0, i) + crush.getSample (0, i) + space.getSample (0, i))
                                          + (dry.getSample (1, i) + crush.getSample (1, i) + space.getSample (1, i))) * g;
                const float ax = std::abs (x);
                if (ax > 0.95f) x = std::copysign (0.95f + 0.05f * std::tanh ((ax - 0.95f) / 0.05f), x);
                out.setSample (c, done + i, x);
            }
        }
        done += n;
    }
}
} // namespace cb
