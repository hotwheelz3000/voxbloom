// VoxBloom - headless test runner
// Usage: VoxBloomTests [snapshotDir]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include <iostream>
#include <random>

static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

static void setParam (VoxBloomProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

// vocal-ish test signal: harmonic tone with vibrato + sibilant noise bursts + syllable envelope
static void makeVocal (juce::AudioBuffer<float>& b, double fs, float level, int seed = 1)
{
    std::mt19937 rng ((unsigned) seed);
    std::normal_distribution<float> nd (0.0f, 1.0f);
    double ph = 0;
    float hpState = 0, prev = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / fs;
        const double f0 = 196.0 * (1.0 + 0.01 * std::sin (2 * vb::kPi * 5.5 * t));
        ph += 2 * vb::kPi * f0 / fs;
        float s = 0;
        for (int h = 1; h <= 12; ++h) s += (float) (std::sin (ph * h) / (h * 1.2));
        const float syl = (float) std::pow (std::max (0.0, std::sin (2 * vb::kPi * 2.0 * t)), 0.5);
        float n = nd (rng);
        hpState = 0.6f * (hpState + n - prev); prev = n;            // crude high-pass for "ss" noise
        const bool sib = std::fmod (t, 1.0) > 0.85;
        const float v = level * (0.5f * s * syl + (sib ? 0.6f * hpState : 0.02f * hpState));
        for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, v);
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

static void runBlocks (VoxBloomProcessor& p, juce::AudioBuffer<float>& io, int block)
{
    juce::MidiBuffer midi;
    for (int pos = 0; pos < io.getNumSamples(); pos += block)
    {
        const int n = std::min (block, io.getNumSamples() - pos);
        juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), io.getNumChannels(), pos, n);
        p.processBlock (view, midi);
    }
}

static double bandEnergy (const juce::AudioBuffer<float>& b, double fs, double f0, double q)
{
    vb::Biquad bp; bp.bandPass (fs, f0, q);
    double e = 0;
    for (int i = 0; i < b.getNumSamples(); ++i) { const float y = bp.process (b.getSample (0, i)); e += y * y; }
    return e;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::cout << "VoxBloom test runner\n";

    // 1. defaults are transparent
    {
        std::cout << "[1] default settings pass audio unchanged\n";
        VoxBloomProcessor p; p.prepareToPlay (48000, 512);
        juce::AudioBuffer<float> in (2, 48000); makeVocal (in, 48000, 0.5f);
        juce::AudioBuffer<float> out (in);
        runBlocks (p, out, 512);
        float maxErr = 0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) maxErr = std::max (maxErr, std::abs (in.getSample (c, i) - out.getSample (c, i)));
        std::cout << "    max deviation " << maxErr << "\n";
        CHECK (maxErr < 1.0e-4f, "default chain should be transparent");
    }

    // 2. every factory preset at several sample rates / block sizes
    {
        std::cout << "[2] all 20 presets x 3 sample rates x odd block sizes: finite, sane levels, tail\n";
        CHECK (vb::numFactoryPresets == 20, "20 factory presets");
        const double rates[] = { 44100, 48000, 96000 };
        const int blocks[] = { 1, 37, 512 };
        for (int pi = 0; pi < vb::numFactoryPresets; ++pi)
            for (int ri = 0; ri < 3; ++ri)
            {
                VoxBloomProcessor p;
                const int block = blocks[(pi + ri) % 3];
                p.prepareToPlay (rates[ri], block == 1 ? 64 : block);
                p.setCurrentProgram (pi);
                const int len = (int) (rates[ri] * 3.0);
                juce::AudioBuffer<float> buf (2, len); makeVocal (buf, rates[ri], 0.5f, pi + 3);
                for (int i = (int) (rates[ri] * 2.0); i < len; ++i) { buf.setSample (0, i, 0); buf.setSample (1, i, 0); } // last 1 s silence
                runBlocks (p, buf, block);
                const float pk = peak (buf);
                CHECK (allFinite (buf), juce::String (vb::factoryPresets[pi].name) + " produced non-finite samples");
                CHECK (pk > 0.05f && pk < 4.0f, juce::String (vb::factoryPresets[pi].name) + " peak out of range: " + juce::String (pk));
                CHECK (p.getProgramName (pi) == vb::factoryPresets[pi].name, "program name");
            }
        std::cout << "    done\n";
    }

    // 3. compressor narrows dynamics
    {
        std::cout << "[3] compressor reduces level difference between loud and quiet input\n";
        auto measure = [] (float amount, float level)
        {
            VoxBloomProcessor p; p.prepareToPlay (48000, 256);
            setParam (p, ParamID::compress, amount);
            juce::AudioBuffer<float> b (2, 96000); makeVocal (b, 48000, level);
            runBlocks (p, b, 256);
            return b.getRMSLevel (0, 48000, 48000);
        };
        const float rawSpread = vb::gainToDb (measure (0, 0.8f)) - vb::gainToDb (measure (0, 0.1f));
        const float compSpread = vb::gainToDb (measure (10, 0.8f)) - vb::gainToDb (measure (10, 0.1f));
        std::cout << "    spread " << rawSpread << " dB -> " << compSpread << " dB\n";
        CHECK (compSpread < rawSpread - 6.0f, "compress 10 should shrink dynamics by > 6 dB");
    }

    // 4. de-esser targets sibilance
    {
        std::cout << "[4] de-esser cuts 7 kHz band far more than 300 Hz band\n";
        auto run = [] (float amount, juce::AudioBuffer<float>& b)
        {
            VoxBloomProcessor p; p.prepareToPlay (48000, 256);
            setParam (p, ParamID::deess, amount);
            makeVocal (b, 48000, 0.7f);
            runBlocks (p, b, 256);
        };
        juce::AudioBuffer<float> a (2, 96000), d (2, 96000);
        run (0, a); run (10, d);
        const double hiCut = 10 * std::log10 (bandEnergy (d, 48000, 7000, 1.5) / bandEnergy (a, 48000, 7000, 1.5));
        const double loCut = 10 * std::log10 (bandEnergy (d, 48000, 300, 1.5) / bandEnergy (a, 48000, 300, 1.5));
        std::cout << "    7 kHz " << hiCut << " dB, 300 Hz " << loCut << " dB\n";
        CHECK (hiCut < -3.0 && std::abs (loCut) < 0.5, "de-esser should be band-selective");
    }

    // 5. EQ shelves move the right bands
    {
        std::cout << "[5] bass / treble shelves boost the right bands\n";
        VoxBloomProcessor p; p.prepareToPlay (48000, 256);
        setParam (p, ParamID::bass, 9); setParam (p, ParamID::bassMode, 2); setParam (p, ParamID::treble, -9);
        juce::AudioBuffer<float> b (2, 96000), ref (2, 96000);
        makeVocal (b, 48000, 0.3f); makeVocal (ref, 48000, 0.3f);
        runBlocks (p, b, 256);
        const double lo = 10 * std::log10 (bandEnergy (b, 48000, 196, 4) / bandEnergy (ref, 48000, 196, 4));
        const double hi = 10 * std::log10 (bandEnergy (b, 48000, 10000, 2) / bandEnergy (ref, 48000, 10000, 2));
        std::cout << "    196 Hz " << lo << " dB, 10 kHz " << hi << " dB\n";
        CHECK (lo > 5 && hi < -5, "shelves");
    }

    // 6. doubler widens, reverb/delay leave tails
    {
        std::cout << "[6] doubler creates stereo difference; reverb + delay leave a tail\n";
        VoxBloomProcessor p; p.prepareToPlay (48000, 512);
        setParam (p, ParamID::doubler, 8); setParam (p, ParamID::reverb, 6); setParam (p, ParamID::delay, 6); setParam (p, ParamID::delayType, 2);
        juce::AudioBuffer<float> b (2, 48000 * 3); makeVocal (b, 48000, 0.5f);
        for (int i = 48000; i < b.getNumSamples(); ++i) { b.setSample (0, i, 0); b.setSample (1, i, 0); }
        runBlocks (p, b, 512);
        double side = 0;
        for (int i = 0; i < 48000; ++i) side += std::abs (b.getSample (0, i) - b.getSample (1, i));
        const float tail = b.getRMSLevel (0, 48000 + 24000, 24000);
        std::cout << "    mean |L-R| " << side / 48000 << ", tail RMS " << tail << "\n";
        CHECK (side / 48000 > 0.005, "doubler width");
        CHECK (tail > 1.0e-3f, "tail present");
    }

    // 7. mono layouts
    {
        std::cout << "[7] mono->mono and mono->stereo layouts\n";
        VoxBloomProcessor p;
        juce::AudioProcessor::BusesLayout mm; mm.inputBuses.add (juce::AudioChannelSet::mono()); mm.outputBuses.add (juce::AudioChannelSet::mono());
        juce::AudioProcessor::BusesLayout ms; ms.inputBuses.add (juce::AudioChannelSet::mono()); ms.outputBuses.add (juce::AudioChannelSet::stereo());
        juce::AudioProcessor::BusesLayout sm; sm.inputBuses.add (juce::AudioChannelSet::stereo()); sm.outputBuses.add (juce::AudioChannelSet::mono());
        CHECK (p.checkBusesLayoutSupported (mm), "mono->mono supported");
        CHECK (p.checkBusesLayoutSupported (ms), "mono->stereo supported");
        CHECK (! p.checkBusesLayoutSupported (sm), "stereo->mono rejected");
        p.setBusesLayout (mm);
        p.prepareToPlay (44100, 128);
        p.setCurrentProgram (12);
        juce::AudioBuffer<float> b (1, 44100); makeVocal (b, 44100, 0.5f);
        runBlocks (p, b, 128);
        CHECK (allFinite (b) && peak (b) > 0.05f, "mono processing");
    }

    // 8. state round-trip + A/B
    {
        std::cout << "[8] state save/restore and A/B compare\n";
        VoxBloomProcessor a; a.setCurrentProgram (5);
        setParam (a, ParamID::mix, 63.0f);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        VoxBloomProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (std::abs (b.apvts.getRawParameterValue (ParamID::mix)->load() - 63.0f) < 0.11f, "mix restored");
        CHECK (std::abs (b.apvts.getRawParameterValue (ParamID::compress)->load() - vb::factoryPresets[5].compress) < 0.02f, "compress restored");
        CHECK (b.currentPresetName == vb::factoryPresets[5].name, "preset name restored");

        VoxBloomProcessor c; c.setCurrentProgram (1);
        c.switchAB (1); c.setCurrentProgram (7);
        c.switchAB (0);
        CHECK (std::abs (c.apvts.getRawParameterValue (ParamID::reverb)->load() - vb::factoryPresets[1].reverb) < 0.02f, "A slot recalled");
        c.switchAB (1);
        CHECK (std::abs (c.apvts.getRawParameterValue (ParamID::reverb)->load() - vb::factoryPresets[7].reverb) < 0.02f, "B slot recalled");
    }

    // 9. user preset save/load
    {
        std::cout << "[9] user preset save/load\n";
        VoxBloomProcessor p; p.setCurrentProgram (3);
        const auto name = "zz VoxBloom Test " + juce::String (juce::Random::getSystemRandom().nextInt (100000));
        CHECK (p.saveUserPreset (name), "save user preset");
        auto f = VoxBloomProcessor::getUserPresetFolder().getChildFile (name + ".vbpreset");
        VoxBloomProcessor q;
        CHECK (q.loadUserPreset (f), "load user preset");
        CHECK (std::abs (q.apvts.getRawParameterValue (ParamID::doubler)->load() - vb::factoryPresets[3].doubler) < 0.02f, "user preset values");
        f.deleteFile();
    }

    // 10. editor snapshots (resizable UI)
    if (argc > 1)
    {
        std::cout << "[10] editor snapshots\n";
        juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        dir.createDirectory();
        VoxBloomProcessor p; p.prepareToPlay (48000, 512); p.setCurrentProgram (3);
        // feed some audio so meters show something
        juce::AudioBuffer<float> b (2, 4096); makeVocal (b, 48000, 0.6f); runBlocks (p, b, 512);
        for (int w : { 1000, 1600, 720 })
        {
            p.editorWidth = w;
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == w && std::abs (ed->getHeight() - w * 0.6) <= 1.0, "editor size " + juce::String (w));
            if (auto* t = dynamic_cast<juce::Timer*> (ed.get())) t->stopTimer();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png;
            auto out = dir.getChildFile ("VoxBloom_UI_" + juce::String (w) + ".png");
            out.deleteFile();
            juce::FileOutputStream os (out);
            CHECK (png.writeImageToStream (img, os), "snapshot written");
        }
    }

    std::cout << "\n" << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
