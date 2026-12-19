// BeatBloom - headless test runner
// Usage: BeatBloomTests [snapshotDir]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include <iostream>
#include <random>

static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

static void setParam (BeatBloomProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

// synthetic drum loop at 90 BPM: kick (pitched sine drop), snare (tone + noise), hats (high noise, panned)
static void makeBeat (juce::AudioBuffer<float>& b, double fs, float level, int seed = 1)
{
    std::mt19937 rng ((unsigned) seed);
    std::normal_distribution<float> nd (0.0f, 1.0f);
    const double step = 60.0 / 90.0 / 4.0; // 16th notes
    float hp = 0, prev = 0;
    double kph = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / fs;
        const int s16 = (int) (t / step) % 16;
        const double ts = std::fmod (t, step);
        const double tb = std::fmod (t, step * 16);
        // kick on 1 and the "and" of 2 (16th 0, 6, 10)
        double kt = 1e9;
        for (int k : { 0, 6, 10 }) { const double d = tb - k * step; if (d >= 0) kt = std::min (kt, d); }
        const double kf = 45.0 + 110.0 * std::exp (-kt * 30.0);
        kph += 2 * vb::kPi * kf / fs;
        const float kick = (float) (std::sin (kph) * std::exp (-kt * 7.0)) * (kt < 0.6 ? 1.0f : 0.0f);
        // snare on 2 and 4 (16th 4, 12)
        double st = 1e9;
        for (int k : { 4, 12 }) { const double d = tb - k * step; if (d >= 0) st = std::min (st, d); }
        float n = nd (rng);
        hp = 0.7f * (hp + n - prev); prev = n;
        const float snare = (float) ((0.5 * std::sin (2 * vb::kPi * 190 * st) + 0.8 * n) * std::exp (-st * 18.0)) * (st < 0.4 ? 1.0f : 0.0f);
        const float hat = (float) (hp * std::exp (-ts * 60.0)) * ((s16 % 2 == 0) ? 0.35f : 0.2f);
        const float mono = level * (0.9f * kick + 0.55f * snare);
        b.setSample (0, i, mono + level * hat * 0.8f);
        if (b.getNumChannels() > 1) b.setSample (1, i, mono + level * hat * 0.4f);
    }
}

static float peak (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples()); }
static bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}
static float crestDb (const juce::AudioBuffer<float>& b, int start, int len)
{
    return vb::gainToDb (b.getMagnitude (0, start, len) / juce::jmax (1.0e-9f, b.getRMSLevel (0, start, len)));
}

static void runBlocks (BeatBloomProcessor& p, juce::AudioBuffer<float>& io, int block)
{
    juce::MidiBuffer midi;
    for (int pos = 0; pos < io.getNumSamples(); pos += block)
    {
        const int n = std::min (block, io.getNumSamples() - pos);
        juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), io.getNumChannels(), pos, n);
        p.processBlock (view, midi);
    }
}

static double bandEnergy (const juce::AudioBuffer<float>& b, int ch, double fs, double f0, double q)
{
    vb::Biquad bp; bp.bandPass (fs, f0, q);
    double e = 0;
    for (int i = 0; i < b.getNumSamples(); ++i) { const float y = bp.process (b.getSample (ch, i)); e += y * y; }
    return e;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::cout << "BeatBloom test runner\n";
    const double fs = 48000;

    { // 1
        std::cout << "[1] default settings pass audio unchanged\n";
        BeatBloomProcessor p; p.prepareToPlay (fs, 512);
        juce::AudioBuffer<float> in (2, 96000); makeBeat (in, fs, 0.5f);
        juce::AudioBuffer<float> out (in);
        runBlocks (p, out, 512);
        float maxErr = 0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) maxErr = std::max (maxErr, std::abs (in.getSample (c, i) - out.getSample (c, i)));
        std::cout << "    max deviation " << maxErr << "\n";
        CHECK (maxErr < 1.0e-4f, "default chain should be transparent");
    }

    { // 2
        std::cout << "[2] all 20 presets x 3 sample rates x odd block sizes: finite, sane levels\n";
        CHECK (vb::numFactoryPresets == 20, "20 factory presets");
        const double rates[] = { 44100, 48000, 96000 };
        const int blocks[] = { 1, 37, 512 };
        for (int pi = 0; pi < vb::numFactoryPresets; ++pi)
            for (int ri = 0; ri < 3; ++ri)
            {
                BeatBloomProcessor p;
                const int block = blocks[(pi + ri) % 3];
                p.prepareToPlay (rates[ri], block == 1 ? 64 : block);
                p.setCurrentProgram (pi);
                juce::AudioBuffer<float> buf (2, (int) (rates[ri] * 3.0)); makeBeat (buf, rates[ri], 0.6f, pi + 3);
                runBlocks (p, buf, block);
                const float pk = peak (buf);
                const auto nm = juce::String (vb::factoryPresets[pi].name);
                CHECK (allFinite (buf), nm + " produced non-finite samples");
                CHECK (pk > 0.05f && pk < 4.0f, nm + " peak out of range: " + juce::String (pk));
                if (vb::factoryPresets[pi].clip) CHECK (pk <= 0.9661f, nm + " exceeded clip ceiling: " + juce::String (pk));
                CHECK (p.getProgramName (pi) == nm, "program name");
            }
        std::cout << "    done\n";
    }

    { // 3
        std::cout << "[3] compressor reduces level difference between loud and quiet input\n";
        auto measure = [&] (float amount, int mode, float level)
        {
            BeatBloomProcessor p; p.prepareToPlay (fs, 256);
            setParam (p, ParamID::compress, amount); setParam (p, ParamID::compMode, (float) mode);
            juce::AudioBuffer<float> b (2, 192000); makeBeat (b, fs, level);
            runBlocks (p, b, 256);
            return b.getRMSLevel (0, 96000, 96000);
        };
        for (int mode = 0; mode < 3; ++mode)
        {
            const float raw = vb::gainToDb (measure (0, mode, 0.8f)) - vb::gainToDb (measure (0, mode, 0.1f));
            const float cmp = vb::gainToDb (measure (10, mode, 0.8f)) - vb::gainToDb (measure (10, mode, 0.1f));
            std::cout << "    mode " << mode << ": spread " << raw << " dB -> " << cmp << " dB\n";
            CHECK (cmp < raw - 6.0f, "compress 10 should shrink dynamics by > 6 dB (mode " + juce::String (mode) + ")");
        }
    }

    { // 4
        std::cout << "[4] transient shaper: + raises crest factor (punch), - removes sustain (tight)\n";
        auto run = [&] (float amount, float& crest, float& rms)
        {
            BeatBloomProcessor p; p.prepareToPlay (fs, 256);
            setParam (p, ParamID::transient, amount);
            juce::AudioBuffer<float> b (2, 192000); makeBeat (b, fs, 0.4f);
            runBlocks (p, b, 256);
            crest = crestDb (b, 48000, 144000);
            rms = vb::gainToDb (b.getRMSLevel (0, 48000, 144000));
        };
        float c0, r0, cp, rp, cm, rm;
        run (0, c0, r0); run (10, cp, rp); run (-10, cm, rm);
        std::cout << "    crest " << c0 << " -> " << cp << " dB at +10; sustain RMS " << r0 << " -> " << rm << " dB at -10\n";
        CHECK (cp > c0 + 1.0f, "transient + adds punch");
        CHECK (rm < r0 - 1.0f, "transient - tightens sustain");
    }

    { // 5
        std::cout << "[5] saturation adds harmonics (all three modes)\n";
        for (int mode = 0; mode < 3; ++mode)
        {
            BeatBloomProcessor p; p.prepareToPlay (fs, 256);
            setParam (p, ParamID::saturate, 8); setParam (p, ParamID::satMode, (float) mode);
            juce::AudioBuffer<float> b (2, 48000), ref (2, 48000);
            for (int i = 0; i < 48000; ++i) { const float v = 0.5f * (float) std::sin (2 * vb::kPi * 200 * i / fs); b.setSample (0, i, v); b.setSample (1, i, v); ref.setSample (0, i, v); }
            runBlocks (p, b, 256);
            const double h3 = 10 * std::log10 ((bandEnergy (b, 0, fs, 600, 8) + 1e-12) / (bandEnergy (b, 0, fs, 200, 8) + 1e-12));
            const double r3 = 10 * std::log10 ((bandEnergy (ref, 0, fs, 600, 8) + 1e-12) / (bandEnergy (ref, 0, fs, 200, 8) + 1e-12));
            std::cout << "    mode " << mode << ": 3rd harmonic " << r3 << " -> " << h3 << " dB rel. fundamental\n";
            CHECK (h3 > r3 + 10.0 && allFinite (b), "saturation mode " + juce::String (mode));
        }
    }

    { // 6
        std::cout << "[6] width: 0% = mono, 200% widens highs and keeps lows mono\n";
        auto run = [&] (float w, juce::AudioBuffer<float>& b)
        {
            BeatBloomProcessor p;
            setParam (p, ParamID::width, w);
            p.prepareToPlay (fs, 256);
            std::mt19937 rng (9); std::normal_distribution<float> nd (0, 0.2f);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float lo = 0.3f * (float) std::sin (2 * vb::kPi * 60 * i / fs);
                b.setSample (0, i, lo + nd (rng)); b.setSample (1, i, -0.5f * lo + nd (rng)); // decorrelated highs, wide low
            }
            runBlocks (p, b, 256);
        };
        juce::AudioBuffer<float> m (2, 48000), w2 (2, 48000), w1 (2, 48000);
        run (0, m); run (200, w2); run (100, w1);
        float diff = 0; for (int i = 0; i < 48000; ++i) diff = std::max (diff, std::abs (m.getSample (0, i) - m.getSample (1, i)));
        auto sideEnergy = [&] (juce::AudioBuffer<float>& b, double f)
        {
            juce::AudioBuffer<float> s (1, b.getNumSamples());
            for (int i = 0; i < b.getNumSamples(); ++i) s.setSample (0, i, 0.5f * (b.getSample (0, i) - b.getSample (1, i)));
            return bandEnergy (s, 0, fs, f, 2);
        };
        const double hiGain = 10 * std::log10 (sideEnergy (w2, 5000) / sideEnergy (w1, 5000));
        const double loGain = 10 * std::log10 ((sideEnergy (w2, 60) + 1e-12) / sideEnergy (w1, 60));
        std::cout << "    mono max |L-R| " << diff << ", side @5k " << hiGain << " dB, side @60Hz " << loGain << " dB\n";
        CHECK (diff < 1.0e-5f, "width 0 is mono");
        CHECK (hiGain > 4.0 && loGain < -10.0, "width 200 widens highs, monos lows");
    }

    { // 7
        std::cout << "[7] clip keeps hot input under -0.3 dBFS; room leaves a tail\n";
        BeatBloomProcessor p; p.prepareToPlay (fs, 512);
        setParam (p, ParamID::clip, 1); setParam (p, ParamID::input, 12); setParam (p, ParamID::room, 6);
        juce::AudioBuffer<float> b (2, 48000 * 3); makeBeat (b, fs, 0.9f);
        for (int i = 96000; i < b.getNumSamples(); ++i) { b.setSample (0, i, 0); b.setSample (1, i, 0); }
        runBlocks (p, b, 512);
        const float pk = peak (b), tail = b.getRMSLevel (0, 96000 + 9600, 9600);
        std::cout << "    peak " << pk << ", tail RMS " << tail << ", clip GR " << p.clipGrDb.load() << "\n";
        CHECK (pk <= 0.9661f, "clip ceiling");
        CHECK (tail > 1.0e-4f, "room tail");
    }

    { // 8
        std::cout << "[8] mono->mono and mono->stereo layouts\n";
        BeatBloomProcessor p;
        juce::AudioProcessor::BusesLayout mm; mm.inputBuses.add (juce::AudioChannelSet::mono()); mm.outputBuses.add (juce::AudioChannelSet::mono());
        juce::AudioProcessor::BusesLayout ms; ms.inputBuses.add (juce::AudioChannelSet::mono()); ms.outputBuses.add (juce::AudioChannelSet::stereo());
        juce::AudioProcessor::BusesLayout sm; sm.inputBuses.add (juce::AudioChannelSet::stereo()); sm.outputBuses.add (juce::AudioChannelSet::mono());
        CHECK (p.checkBusesLayoutSupported (mm), "mono->mono supported");
        CHECK (p.checkBusesLayoutSupported (ms), "mono->stereo supported");
        CHECK (! p.checkBusesLayoutSupported (sm), "stereo->mono rejected");
        p.setBusesLayout (mm);
        p.prepareToPlay (44100, 128);
        p.setCurrentProgram (1);
        juce::AudioBuffer<float> b (1, 44100); makeBeat (b, 44100, 0.5f);
        runBlocks (p, b, 128);
        CHECK (allFinite (b) && peak (b) > 0.05f, "mono processing");
    }

    { // 9
        std::cout << "[9] state save/restore and A/B compare\n";
        BeatBloomProcessor a; a.setCurrentProgram (5);
        setParam (a, ParamID::mix, 63.0f);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        BeatBloomProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (std::abs (b.apvts.getRawParameterValue (ParamID::mix)->load() - 63.0f) < 0.11f, "mix restored");
        CHECK (std::abs (b.apvts.getRawParameterValue (ParamID::compress)->load() - vb::factoryPresets[5].compress) < 0.02f, "compress restored");
        CHECK ((b.apvts.getRawParameterValue (ParamID::clip)->load() > 0.5f) == (vb::factoryPresets[5].clip == 1), "clip restored");
        CHECK (b.currentPresetName == vb::factoryPresets[5].name, "preset name restored");

        BeatBloomProcessor c; c.setCurrentProgram (1);
        c.switchAB (1); c.setCurrentProgram (16);
        c.switchAB (0);
        CHECK (std::abs (c.apvts.getRawParameterValue (ParamID::room)->load() - vb::factoryPresets[1].room) < 0.02f, "A slot recalled");
        c.switchAB (1);
        CHECK (std::abs (c.apvts.getRawParameterValue (ParamID::room)->load() - vb::factoryPresets[16].room) < 0.02f, "B slot recalled");
    }

    { // 10
        std::cout << "[10] user preset save/load\n";
        BeatBloomProcessor p; p.setCurrentProgram (3);
        const auto name = "zz BeatBloom Test " + juce::String (juce::Random::getSystemRandom().nextInt (100000));
        CHECK (p.saveUserPreset (name), "save user preset");
        auto f = BeatBloomProcessor::getUserPresetFolder().getChildFile (name + ".bbpreset");
        BeatBloomProcessor q;
        CHECK (q.loadUserPreset (f), "load user preset");
        CHECK (std::abs (q.apvts.getRawParameterValue (ParamID::width)->load() - vb::factoryPresets[3].width) < 0.11f, "user preset values");
        f.deleteFile();
    }

    if (argc > 1)
    { // 11
        std::cout << "[11] editor snapshots\n";
        juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        dir.createDirectory();
        BeatBloomProcessor p; p.prepareToPlay (fs, 512); p.setCurrentProgram (1);
        juce::AudioBuffer<float> b (2, 4096); makeBeat (b, fs, 0.6f); runBlocks (p, b, 512);
        for (int w : { 1000, 1600, 720 })
        {
            p.editorWidth = w;
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == w && std::abs (ed->getHeight() - w * 0.6) <= 1.0, "editor size " + juce::String (w));
            if (auto* t = dynamic_cast<juce::Timer*> (ed.get())) t->stopTimer();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png;
            auto out = dir.getChildFile ("BeatBloom_UI_" + juce::String (w) + ".png");
            out.deleteFile();
            juce::FileOutputStream os (out);
            CHECK (png.writeImageToStream (img, os), "snapshot written");
        }
    }

    std::cout << "\n" << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
