// ChopBloom - headless test runner
// Usage: ChopBloomTests [snapshotDir]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../src/ChopProcessor.h"
#include "../src/ChopEditor.h"
#include "TestLoops.h"
#include <iostream>

static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

static void setParam (ChopBloomProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static void run (ChopBloomProcessor& p, juce::AudioBuffer<float>& b, int block, juce::MidiBuffer* midi = nullptr)
{
    juce::MidiBuffer empty;
    for (int pos = 0; pos < b.getNumSamples(); pos += block)
    {
        const int n = std::min (block, b.getNumSamples() - pos);
        juce::AudioBuffer<float> view (b.getArrayOfWritePointers(), b.getNumChannels(), pos, n);
        juce::MidiBuffer m;
        if (midi) for (const auto ev : *midi) if (ev.samplePosition >= pos && ev.samplePosition < pos + n) m.addEvent (ev.getMessage(), ev.samplePosition - pos);
        p.processBlock (view, midi ? m : empty);
    }
}

// a loop of short clicks every quarter note at 120 BPM (one bar at 48 kHz)
static juce::AudioBuffer<float> clicks (double fs, int hits)
{
    juce::AudioBuffer<float> b (2, (int) (fs * 2.0));
    b.clear();
    for (int h = 0; h < hits; ++h)
        for (int i = 0; i < 300; ++i)
        {
            const float v = std::sin (i * 0.3f) * std::exp (-i / 60.0f) * 0.8f;
            const int at = (int) (h * b.getNumSamples() / (double) hits) + i;
            b.setSample (0, at, v); b.setSample (1, at, v);
        }
    return b;
}

static juce::AudioBuffer<float> sine (double fs, double hz, double secs)
{
    juce::AudioBuffer<float> b (2, (int) (fs * secs));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float v = 0.5f * (float) std::sin (2.0 * cb::kPi * hz * i / fs);
        b.setSample (0, i, v); b.setSample (1, i, v);
    }
    return b;
}

static double frequency (const juce::AudioBuffer<float>& b, double fs)
{
    const int a = b.getNumSamples() / 4, e = b.getNumSamples() * 3 / 4;
    int crossings = 0;
    for (int i = a + 1; i < e; ++i) if ((b.getSample (0, i - 1) < 0) != (b.getSample (0, i) < 0)) ++crossings;
    return crossings / 2.0 / ((e - a) / fs);
}

static juce::File writeWav (const juce::AudioBuffer<float>& b, double fs, const juce::String& name)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    f.deleteFile();
    juce::WavAudioFormat wav;
    auto os = std::make_unique<juce::FileOutputStream> (f);
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), fs, 2, 24, {}, 0));
    os.release();
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

// Loads synthetic test loops as files, the way a user would.
static void loadTestLoops (ChopBloomProcessor& p, std::initializer_list<int> ids)
{
    int slot = 0;
    for (int id : ids)
    {
        const auto name = juce::String (cb::demo::loops[id].name) + " " + juce::String ((int) cb::demo::loops[id].bpm) + " bpm.wav";
        auto f = writeWav (cb::demo::make (id), cb::demo::rate, name);
        p.loadFile (slot++, f);
        f.deleteFile();
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double fs = 48000.0;

    { // 1
        std::cout << "[1] ChopBloom starts empty; every factory preset plays your loops and never adds audio\n";
        {
            ChopBloomProcessor fresh;
            CHECK (fresh.getLoops()->isEmpty(), "no loops built in");
            for (int i = 0; i < cb::numFactoryPresets(); ++i) fresh.setCurrentProgram (i);
            CHECK (fresh.getLoops()->isEmpty(), "presets don't load audio");
        }
        for (int i = 0; i < cb::numFactoryPresets(); ++i)
        {
            ChopBloomProcessor p;
            p.prepareToPlay (fs, 512);
            loadTestLoops (p, { 0, 4 });
            const auto before = p.getLoops()->loops[0]->original;
            p.setCurrentProgram (i);
            CHECK (p.getLoops()->loops[0]->original == before && ! p.getLoops()->loops[2], juce::String ("keeps your loops: ") + cb::factoryPresets()[(size_t) (i)].name);
            setParam (p, CbID::play, 1);
            juce::AudioBuffer<float> b (2, (int) fs * 3);
            run (p, b, 512);
            const bool empty = p.getLoops()->isEmpty();
            const float pk = b.getMagnitude (0, b.getNumSamples());
            CHECK (allFinite (b), juce::String ("finite: ") + cb::factoryPresets()[(size_t) (i)].name);
            CHECK (pk < 1.0f, juce::String ("under 0 dBFS: ") + cb::factoryPresets()[(size_t) (i)].name);
            CHECK (! empty && pk > 0.02f, juce::String ("makes sound: ") + cb::factoryPresets()[(size_t) (i)].name);
        }
    }

    { // 2
        std::cout << "[2] slicing modes\n";
        auto a = clicks (fs, 8);
        auto t = cb::analysis::slice (a, fs, cb::transient, 0.6f, 16, 16, 4);
        auto e = cb::analysis::slice (a, fs, cb::count, 0.6f, 12, 16, 4);
        auto g = cb::analysis::slice (a, fs, cb::grid, 0.6f, 16, 8, 4);
        auto r = cb::analysis::slice (a, fs, cb::rms, 0.6f, 16, 16, 4);
        std::cout << "    transient " << t.size() << ", equal " << e.size() << ", grid " << g.size() << ", loudness " << r.size() << "\n";
        CHECK (t.size() == 8, "transient finds 8 clicks");
        CHECK (e.size() == 12, "equal makes 12");
        CHECK (g.size() == 8, "grid 1/8 over 4 beats makes 8");
        CHECK (r.size() == 8, "loudness finds 8 clicks");
        bool close = true;
        for (size_t i = 1; i < t.size(); ++i) close &= std::abs (t[i] - (int) (i * a.getNumSamples() / 8.0)) < (int) (fs * 0.006);
        CHECK (close, "transient markers land on the clicks");
        CHECK (t.front() == 0 && e.front() == 0, "first slice starts at 0");
    }

    { // 3
        std::cout << "[3] tempo and key detection\n";
        cb::Loop keys; keys.original = keys.audio = std::make_shared<juce::AudioBuffer<float>> (cb::demo::make (4)); keys.sourceRate = cb::demo::rate; keys.name = "Velvet Keys";
        cb::analysis::guessTempo (keys); cb::analysis::detectKey (keys);
        std::cout << "    keys loop: " << keys.bpm << " BPM, " << cb::analysis::keyName (keys.key, keys.minor) << "\n";
        CHECK (std::abs (keys.bpm - 85.0) < 0.5, "keys tempo from length");
        CHECK ((keys.key == 5 && keys.minor) || (keys.key == 8 && ! keys.minor), "keys in F minor (or relative Ab)");
        cb::Loop drums; drums.original = drums.audio = std::make_shared<juce::AudioBuffer<float>> (cb::demo::make (0)); drums.sourceRate = cb::demo::rate;
        cb::analysis::detectKey (drums);
        CHECK (drums.key == -1, "drum loop has no key");
        cb::Loop named; named.original = named.audio = drums.audio; named.sourceRate = 44100; named.name = "my loop 93 bpm";
        cb::analysis::guessTempo (named);
        CHECK (std::abs (named.bpm - 93) < 0.01 && named.bpmFromName, "bpm from the file name");
        cb::LoopSet set;
        auto pad = std::make_shared<cb::Loop>(); pad->original = pad->audio = std::make_shared<juce::AudioBuffer<float>> (cb::demo::make (7)); pad->sourceRate = cb::demo::rate;
        cb::analysis::detectKey (*pad);
        std::cout << "    pad loop: " << cb::analysis::keyName (pad->key, pad->minor) << "\n";
        set.loops[0] = std::make_shared<cb::Loop> (keys); set.loops[1] = pad;
        cb::analysis::matchKeys (set, true);
        CHECK (set.loops[0]->keyShift == 0, "first loop stays put");
        const int rel0 = (keys.key + (keys.minor ? 3 : 0)) % 12, rel1 = (pad->key + (pad->minor ? 3 : 0)) % 12;
        CHECK (pad->key < 0 || ((rel1 + (int) set.loops[1]->keyShift + 12) % 12 == rel0), "second loop shifted to match");
        cb::analysis::matchKeys (set, false);
        CHECK (set.loops[1]->keyShift == 0, "key match off resets");
    }

    { // 4
        std::cout << "[4] sequencer timing follows the tempo\n";
        ChopBloomProcessor p;
        p.prepareToPlay (fs, 256);
        p.setCurrentProgram (0); // Init: in order, no effects
        auto f = writeWav (clicks (fs, 1), fs, "chopbloom_click.wav");
        CHECK (p.loadFile (0, f).isEmpty(), "load wav");
        setParam (p, CbID::sliceMode, cb::count); setParam (p, CbID::count, 2);
        p.reslice();
        auto pat = p.getPattern();
        for (auto& s : pat.steps) { s = cb::Step{}; s.slice = 0; }
        p.setPattern (pat);
        setParam (p, CbID::bpm, 120); setParam (p, CbID::play, 1);
        juce::AudioBuffer<float> b (2, (int) fs); b.clear();
        run (p, b, 256);
        std::vector<int> onsets;
        for (int i = 1; i < b.getNumSamples(); ++i)
            if (std::abs (b.getSample (0, i)) > 0.05f && (onsets.empty() || i - onsets.back() > 2000)) onsets.push_back (i);
        const double sixteenth = fs * 60.0 / 120.0 / 4.0;
        bool ok = onsets.size() >= 7;
        for (size_t i = 0; i < onsets.size(); ++i) ok &= std::abs (onsets[i] - i * sixteenth) < 40;
        std::cout << "    " << onsets.size() << " hits in 1 s at 120 BPM\n";
        CHECK (ok, "a hit every 16th note");

        setParam (p, CbID::chance, 0);
        juce::AudioBuffer<float> q (2, (int) fs); q.clear();
        run (p, q, 256);
        CHECK (q.getMagnitude (0, (int) (fs * 0.3), (int) (fs * 0.7)) < 1.0e-4f, "chance 0 is silent");
        setParam (p, CbID::chance, 1);

        auto r = p.getPattern(); r.steps[0].ratchet = 4; p.setPattern (r);
        setParam (p, CbID::play, 0); run (p, q, 256); setParam (p, CbID::play, 1);
        juce::AudioBuffer<float> rb (2, (int) (fs * 0.1)); rb.clear();
        run (p, rb, 256);
        int hits = 0;
        for (int i = 1, last = -5000; i < rb.getNumSamples(); ++i)
            if (std::abs (rb.getSample (0, i)) > 0.05f && i - last > 1000) { ++hits; last = i; }
        CHECK (hits == 4, "ratchet 4 plays four hits in the first step (got " + juce::String (hits) + ")");
        f.deleteFile();
    }

    { // 5
        std::cout << "[5] MIDI keys play slices\n";
        ChopBloomProcessor p;
        p.prepareToPlay (fs, 512);
        loadTestLoops (p, { 0 });
        setParam (p, CbID::play, 0);
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, cb::firstNote, (juce::uint8) 120), 1000);
        m.addEvent (juce::MidiMessage::noteOff (1, cb::firstNote), 20000);
        juce::AudioBuffer<float> b (2, 40000); b.clear();
        run (p, b, 512, &m);
        CHECK (b.getMagnitude (0, 0, 1000) < 1.0e-6f, "silent before the note");
        CHECK (b.getMagnitude (0, 1000, 4000) > 0.05f, "note C1 plays slice 1");
        CHECK (b.getMagnitude (0, 22000, 10000) < 1.0e-3f, "note off stops it");
    }

    { // 6
        std::cout << "[6] shuffle keeps locked steps, split keeps references\n";
        ChopBloomProcessor p;
        loadTestLoops (p, { 0, 2, 4, 6 });
        p.setCurrentProgram (13);
        auto before = p.getPattern();
        before.steps[3].locked = true; before.steps[3].slice = 1; before.steps[3].loop = 0;
        p.setPattern (before);
        bool changed = false;
        for (int i = 0; i < 5; ++i)
        {
            p.shuffle();
            const auto a = p.getPattern();
            CHECK (a.steps[3].slice == 1 && a.steps[3].loop == 0 && a.steps[3].locked, "locked step unchanged");
            for (int s = 0; s < cb::maxSteps; ++s) if (s != 3 && (a.steps[(size_t) s].slice != before.steps[(size_t) s].slice)) changed = true;
        }
        CHECK (changed, "shuffle changes unlocked steps");
        const int n = p.getLoops()->loops[0]->numSlices();
        auto pat = p.getPattern(); pat.steps[5].loop = 0; pat.steps[5].slice = n - 1; pat.steps[5].locked = true; p.setPattern (pat);
        p.splitSlice (0, 0);
        CHECK (p.getLoops()->loops[0]->numSlices() == n + 1, "split adds a slice");
        CHECK (p.getPattern().steps[5].slice == n, "later steps still point at the same audio");
    }

    { // 7
        std::cout << "[7] project save and restore, including your own audio\n";
        ChopBloomProcessor a;
        a.setCurrentProgram (0);
        auto f = writeWav (clicks (fs, 8), fs, "chopbloom_8clicks.wav");
        CHECK (a.loadFile (1, f).isEmpty(), "load");
        loadTestLoops (a, { 2 }); // slot 0
        auto pat = a.getPattern(); pat.steps[2].bus = 2; pat.steps[2].pitch = 5; pat.steps[2].loop = 1; pat.steps[2].slice = 3; a.setPattern (pat);
        setParam (a, CbID::swing, 0.4f);
        auto markers = a.getLoops()->loops[1]->slices;
        markers.push_back (500);
        a.setMarkers (1, markers);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        f.deleteFile(); // audio must come from the project, not the file
        ChopBloomProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto l = b.getLoops()->loops[1];
        CHECK (l != nullptr && l->length() == a.getLoops()->loops[1]->length(), "user audio restored from the project");
        CHECK (l != nullptr && l->slices == a.getLoops()->loops[1]->slices, "hand-moved markers restored");
        CHECK (b.getLoops()->loops[0] && b.getLoops()->loops[0]->length() == a.getLoops()->loops[0]->length(), "second loop restored");
        const auto s = b.getPattern().steps[2];
        CHECK (s.bus == 2 && s.pitch == 5 && s.loop == 1 && s.slice == 3, "step restored");
        CHECK (std::abs (b.apvts.getRawParameterValue (CbID::swing)->load() - 0.4f) < 0.01f, "swing restored");
    }

    { // 8
        std::cout << "[8] user presets\n";
        ChopBloomProcessor p; loadTestLoops (p, { 5, 7 }); p.setCurrentProgram (6);
        setParam (p, CbID::swing, 0.33f);
        auto pp = p.getPattern(); pp.steps[7].bus = 2; pp.steps[7].ratchet = 3; p.setPattern (pp);
        const auto name = "zz ChopBloom Test " + juce::String (juce::Random::getSystemRandom().nextInt (100000));
        CHECK (p.saveUserPreset (name), "save");
        auto file = ChopBloomProcessor::getUserPresetFolder().getChildFile (name + ".cbpreset");
        CHECK (file.loadFileAsString().length() < 20000 && ! file.loadFileAsString().contains ("audio="), "preset file holds no audio");
        ChopBloomProcessor q;
        loadTestLoops (q, { 0 });
        const auto mine = q.getLoops()->loops[0]->original;
        CHECK (q.loadUserPreset (file), "load");
        CHECK (q.getLoops()->loops[0]->original == mine && ! q.getLoops()->loops[1], "your loops stay loaded");
        CHECK (std::abs (q.apvts.getRawParameterValue (CbID::swing)->load() - 0.33f) < 0.01f, "settings come back");
        CHECK (q.getPattern().steps[7].bus == 2 && q.getPattern().steps[7].ratchet == 3, "steps come back");
        file.deleteFile();
    }

    { // 9
        std::cout << "[9] render for drag-to-DAW\n";
        ChopBloomProcessor p;
        p.prepareToPlay (fs, 512);
        loadTestLoops (p, { 2, 5 });
        p.setCurrentProgram (3);
        setParam (p, CbID::bpm, 120);
        juce::String problem;
        auto f = p.renderToFile (2, problem);
        CHECK (f.existsAsFile(), "file written: " + problem);
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        CHECK (r != nullptr, "readable wav");
        if (r)
        {
            const double secs = r->lengthInSamples / r->sampleRate;
            std::cout << "    " << secs << " s at " << r->sampleRate << " Hz\n";
            CHECK (secs >= 4.0 && secs <= 8.1, "2 bars at 120 BPM plus the tail");
            juce::AudioBuffer<float> b (2, (int) r->lengthInSamples);
            r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
            CHECK (b.getMagnitude (0, b.getNumSamples()) > 0.05f, "render has audio");
        }
        r.reset();
        f.deleteFile();
        ChopBloomProcessor e; e.setCurrentProgram (0);
        CHECK (! e.renderToFile (2, problem).existsAsFile() && problem.isNotEmpty(), "no loop gives a message");
    }

    { // 10
        std::cout << "[10] slicing changes from the host redo the markers\n";
        ChopBloomProcessor p;
        loadTestLoops (p, { 0 });
        setParam (p, CbID::sliceMode, cb::count);
        setParam (p, CbID::count, 5);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        CHECK (p.getLoops()->loops[0]->numSlices() == 5, "equal mode, 5 slices");
    }


    { // 12
        std::cout << "[12] loops stretch to the song tempo and keep their pitch\n";
        ChopBloomProcessor p;
        p.setCurrentProgram (0);
        setParam (p, CbID::bpm, 120);
        auto f = writeWav (sine (fs, 440, 4.0), fs, "chopbloom tone 60 bpm.wav");
        CHECK (p.loadFile (0, f).isEmpty(), "load");
        CHECK (p.waitForRenders (20000), "render finished");
        auto l = p.getLoops()->loops[0];
        std::cout << "    loop " << l->bpm << " BPM -> 120: " << l->length() << " -> " << l->playLength() << " samples\n";
        CHECK (std::abs (l->playLength() - l->length() * 0.5) < 64, "60 BPM loop is half as long at 120 BPM");
        CHECK (std::abs (frequency (*l->audio, fs) - 440.0) < 6.0, "pitch kept while stretching (" + juce::String (frequency (*l->audio, fs), 1) + " Hz)");

        setParam (p, CbID::bpm, 200);
        p.waitForRenders (20000);
        l = p.getLoops()->loops[0];
        CHECK (l->clamped && std::abs (l->playLength() - l->length() * 0.5) < 64, "more than 2x is limited and flagged");

        p.setStretch (0, false);
        p.waitForRenders (20000);
        l = p.getLoops()->loops[0];
        CHECK (l->audio == l->original && ! l->clamped, "stretch off plays the original");

        p.setUserShift (0, 12);
        p.waitForRenders (20000);
        l = p.getLoops()->loops[0];
        CHECK (l->playLength() == l->length(), "shifting keeps the length");
        CHECK (std::abs (frequency (*l->audio, fs) - 880.0) < 12.0, "+12 is an octave up (" + juce::String (frequency (*l->audio, fs), 1) + " Hz)");

        p.setKeyOverride (0, 7 + 12); // G minor
        CHECK (p.getLoops()->loops[0]->effectiveKey() == 7 && p.getLoops()->loops[0]->effectiveMinor(), "key override");
        p.setLoopBpm (0, 90);
        CHECK (std::abs (p.getLoops()->loops[0]->bpm - 90) < 0.01, "loop tempo can be set");

        // the sequencer lands on the grid after stretching a 2-bar loop from 100 to 120 BPM
        ChopBloomProcessor q;
        q.prepareToPlay (fs, 256);
        q.setCurrentProgram (0);
        setParam (q, CbID::bpm, 120);
        auto clicksFile = writeWav (clicks (fs, 1), fs, "chopbloom grid 60 bpm.wav"); // one click per 2 s loop
        q.loadFile (0, clicksFile);
        q.waitForRenders (20000);
        CHECK (std::abs (q.getLoops()->loops[0]->playLength() - fs) < 64, "2 s loop at 60 BPM plays in 1 s at 120 BPM");
        f.deleteFile(); clicksFile.deleteFile();
    }

    { // 13
        std::cout << "[13] hand-moved markers survive slicing changes\n";
        ChopBloomProcessor p;
        loadTestLoops (p, { 0, 2, 4, 6 });
        p.setCurrentProgram (13);
        auto edited = p.getLoops()->loops[0]->slices;
        edited.push_back (777);
        p.setMarkers (0, edited);
        const auto kept = p.getLoops()->loops[0]->slices;
        CHECK (p.getLoops()->loops[0]->edited, "marked as edited");
        setParam (p, CbID::sliceMode, cb::count);
        setParam (p, CbID::count, 6);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        CHECK (p.getLoops()->loops[0]->slices == kept, "edited loop kept its markers");
        CHECK (p.getLoops()->loops[1]->numSlices() == 6, "other loops re-sliced");
        CHECK (p.sliceNotice.contains (p.getLoops()->loops[0]->name), "notice names the loop");
        p.resliceLoop (0);
        CHECK (! p.getLoops()->loops[0]->edited && p.getLoops()->loops[0]->numSlices() == 6, "re-slice this loop");

        juce::MemoryBlock mb;
        auto e = p.getLoops()->loops[1]->slices; e.push_back (999); p.setMarkers (1, e);
        p.setStretch (2, false); p.setUserShift (2, -3);
        p.getStateInformation (mb);
        ChopBloomProcessor r; r.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (r.getLoops()->loops[1]->edited, "edited flag saved");
        CHECK (! r.getLoops()->loops[2]->stretch && r.getLoops()->loops[2]->userShift == -3, "stretch and shift saved");
    }

    if (argc > 1)
    { // 14
        std::cout << "[14] guide, randomize modes, pattern library, clear, undo, pitch, key, gate, tight, fades, share\n";
        CHECK (cb::numFactoryPresets() == 100, "100 factory presets");
        {
            juce::StringArray names;
            for (const auto& f : cb::factoryPresets()) names.addIfNotAlreadyThere (f.name);
            CHECK (names.size() == 100, "preset names are unique");
        }
        ChopBloomProcessor p;
        p.prepareToPlay (fs, 512);
        p.setCurrentProgram (0);
        loadTestLoops (p, { 0, 4, 6 });
        p.waitForRenders (20000);
        const auto loops = p.getLoops();
        CHECK (loops->loops[0]->leads.size() == loops->loops[0]->slices.size()
               && loops->loops[0]->punch.size() == loops->loops[0]->slices.size(), "each slice is measured (lead-in and punch)");

        // Guide: its 'x' steps always play and get the punchiest slices
        setParam (p, CbID::guide, 1);
        setParam (p, CbID::length, 1);
        std::vector<std::pair<float, int>> byPunch;
        for (int l = 0; l < cb::maxLoops; ++l)
            if (const auto& loop = loops->loops[(size_t) l])
                for (int i = 0; i < loop->numSlices(); ++i) byPunch.push_back ({ loop->punch[(size_t) i], loops->globalIndex (l, i) });
        std::sort (byPunch.begin(), byPunch.end(), [] (auto& a, auto& b) { return a.first > b.first; });
        const int punchy = juce::jmax (1, (int) byPunch.size() / 3);
        bool guideOk = true;
        for (int round = 0; round < 20; ++round)
        {
            p.randomize (ChopBloomProcessor::rndAll);
            const auto pat = p.getPattern();
            for (int i = 0; i < 16; ++i)
                if (cb::guides[1].steps[i] == 'x')
                {
                    const auto& s = pat.steps[(size_t) i];
                    const int gi = loops->globalIndex (s.loop, s.slice);
                    bool top = false;
                    for (int k = 0; k < punchy; ++k) top |= byPunch[(size_t) k].second == gi;
                    guideOk &= s.on && top;
                }
        }
        CHECK (guideOk, "Kick guide: main hits always play, on the punchiest slices");
        setParam (p, CbID::guide, 0);

        // randomize one part at a time
        auto before = p.getPattern();
        p.randomize (ChopBloomProcessor::rndSlices);
        auto after = p.getPattern();
        bool rhythmKept = true, loopKept = true;
        for (int i = 0; i < cb::maxSteps; ++i)
        {
            rhythmKept &= before.steps[(size_t) i].on == after.steps[(size_t) i].on && before.steps[(size_t) i].ratchet == after.steps[(size_t) i].ratchet;
            loopKept &= before.steps[(size_t) i].loop == after.steps[(size_t) i].loop;
        }
        CHECK (rhythmKept && loopKept, "Randomize Slices keeps the rhythm and the loops");
        before = after;
        p.randomize (ChopBloomProcessor::rndSamples);
        after = p.getPattern();
        int moved = 0;
        rhythmKept = true;
        for (int i = 0; i < 16; ++i)
        {
            moved += before.steps[(size_t) i].loop != after.steps[(size_t) i].loop;
            rhythmKept &= before.steps[(size_t) i].on == after.steps[(size_t) i].on;
        }
        CHECK (moved == 16 && rhythmKept, "Randomize Samples moves every step to another loop, rhythm kept");

        // pattern library
        const auto slicesBefore = p.getPattern();
        p.applyRhythm (2); // Four on the Floor
        auto pat = p.getPattern();
        bool libOk = true;
        for (int i = 0; i < 16; ++i)
            libOk &= pat.steps[(size_t) i].on == (cb::rhythms[2].steps[i] != '.')
                  && pat.steps[(size_t) i].slice == slicesBefore.steps[(size_t) i].slice;
        CHECK (libOk && p.currentRhythm == 2, "pattern library sets the rhythm and keeps slice choices");
        p.applyRhythm (14); // Reverse Tails
        pat = p.getPattern();
        bool hasRev = false;
        for (int i = 0; i < 16; ++i) hasRev |= pat.steps[(size_t) i].reverse;
        CHECK (hasRev, "rhythms can reverse steps");
        p.randomize (ChopBloomProcessor::rndPitch);
        p.clearPart (ChopBloomProcessor::clrPitch);
        pat = p.getPattern();
        bool flat = true;
        for (const auto& st : pat.steps) flat &= st.pitch == 0;
        CHECK (flat, "Clear Pitch");

        // undo / redo
        juce::Thread::sleep (400);
        const auto snap = p.getPattern();
        auto st = snap.steps[3]; st.pitch = 7; p.setStep (3, st);
        st.pitch = 9; p.setStep (3, st); // quick second edit joins the first
        CHECK (p.undo() && p.getPattern().steps[3].pitch == snap.steps[3].pitch, "one undo reverts a quick run of edits");
        CHECK (p.redo() && p.getPattern().steps[3].pitch == 9, "redo");

        // fade in survives save/restore
        st = p.getPattern().steps[5]; st.fadeIn = 0.4f; st.fade = 0.3f; p.setStep (5, st);
        {
            ChopBloomProcessor q;
            juce::MemoryBlock mb;
            p.getStateInformation (mb);
            q.setStateInformation (mb.getData(), (int) mb.getSize());
            CHECK (std::abs (q.getPattern().steps[5].fadeIn - 0.4f) < 0.001f && std::abs (q.getPattern().steps[5].fade - 0.3f) < 0.001f,
                   "fade in and fade out are saved");
        }

        // gate shortens hits
        auto energy = [&] (float gateValue) {
            ChopBloomProcessor q;
            q.prepareToPlay (fs, 512);
            q.setCurrentProgram (0);
            loadTestLoops (q, { 4 });
            q.waitForRenders (20000);
            setParam (q, CbID::gate, gateValue);
            setParam (q, CbID::play, 1);
            juce::AudioBuffer<float> b (2, (int) fs * 2);
            run (q, b, 512);
            return b.getRMSLevel (0, 0, b.getNumSamples());
        };
        const float full = energy (1.0f), gated = energy (0.25f);
        CHECK (gated < full * 0.85f, "Gate shortens the slices (" + juce::String (gated / full, 2) + ")");

        // global pitch and key target, without speed change
        {
            ChopBloomProcessor q;
            q.prepareToPlay (fs, 512);
            q.setCurrentProgram (0);
            setParam (q, CbID::bpm, 120);
            CHECK (q.loadFile (0, writeWav (sine (fs, 220, 4.0), fs, "chopbloom pitch 120 bpm.wav")).isEmpty(), "load tone");
            q.waitForRenders (20000);
            const int len0 = q.getLoops()->loops[0]->playLength();
            setParam (q, CbID::pitch, 12);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
            q.waitForRenders (20000);
            const auto l = q.getLoops()->loops[0];
            CHECK (std::abs (frequency (*l->audio, fs) - 440.0) < 8.0, "Pitch +12 doubles the pitch (" + juce::String (frequency (*l->audio, fs), 1) + " Hz)");
            CHECK (std::abs (l->playLength() - len0) < 64, "Pitch keeps the length");

            ChopBloomProcessor k;
            k.prepareToPlay (fs, 512);
            k.setCurrentProgram (0);
            loadTestLoops (k, { 4, 6 }); // Fm and Gm
            setParam (k, CbID::keyMatch, 1);
            setParam (k, CbID::keyTarget, 1 + 12 + 2); // D minor
            juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
            k.waitForRenders (20000);
            bool inKey = true;
            for (const auto& x : k.getLoops()->loops)
                if (x && x->effectiveKey() >= 0) inKey &= ((x->effectiveKey() + (x->effectiveMinor() ? 3 : 0) + juce::roundToInt (x->totalShift())) % 12 + 12) % 12 == 5; // D minor or its relative F major
            CHECK (inKey, "Key target moves every tonal loop to D minor (or F major)");
            CHECK (k.songKey().startsWith ("D") && k.songKey().endsWith ("min"), "song key shows " + k.songKey());
        }

        // share file round trip, then Clear All
        juce::String problem;
        const auto shareFile = p.saveShareFile ("ChopBloom test kit", problem);
        CHECK (shareFile.existsAsFile() && shareFile.hasFileExtension ("cbshare"), "share file saved " + problem);
        const auto patBefore = p.getPattern();
        const int slicesTotal = p.getLoops()->totalSlices();
        p.clearAll();
        CHECK (p.getLoops()->isEmpty(), "Clear All removes the loops");
        CHECK (p.loadShareFile (shareFile), "share file opens");
        CHECK (p.getLoops()->totalSlices() == slicesTotal && p.getPattern().steps[5].fadeIn > 0.3f
               && p.getPattern().steps[3].pitch == patBefore.steps[3].pitch, "share file brings back loops, slices and steps");
        shareFile.deleteFile();
    }

    { // 11
        std::cout << "[11] editor snapshots\n";
        juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        dir.createDirectory();
        ChopBloomProcessor p; p.prepareToPlay (fs, 512);
        loadTestLoops (p, { 0, 2, 4, 6 });
        p.setCurrentProgram (13);
        p.waitForRenders (20000);
        setParam (p, CbID::play, 1);
        juce::AudioBuffer<float> b (2, 30000); run (p, b, 512);
        for (int w : { 1180, 1600, 820 })
        {
            p.editorWidth = w;
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == w && std::abs (ed->getHeight() - w * 720.0 / 1180.0) <= 1.0, "editor size " + juce::String (w));
            if (auto* t = dynamic_cast<juce::Timer*> (ed.get())) t->stopTimer();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png;
            auto out = dir.getChildFile ("ChopBloom_UI_" + juce::String (w) + ".png");
            out.deleteFile();
            juce::FileOutputStream os (out);
            CHECK (png.writeImageToStream (img, os), "snapshot written");
        }
        {
            p.editorWidth = 1180;
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            auto* ce = dynamic_cast<ChopBloomEditor*> (ed.get());
            CHECK (ce != nullptr, "editor type");
            if (auto* t = dynamic_cast<juce::Timer*> (ed.get())) t->stopTimer();
            auto shot = [&] (const juce::String& name) {
                ce->getContent().tick();
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                auto out = dir.getChildFile ("ChopBloom_" + name + ".png");
                out.deleteFile();
                juce::FileOutputStream os (out);
                juce::PNGImageFormat png;
                CHECK (png.writeImageToStream (img, os), "snapshot " + name);
            };
            ce->getContent().showTab (1); shot ("Keyboard");
            ce->getContent().showTab (2); shot ("Effects");
            ce->getContent().showTab (0); ce->getContent().openLoopEditor (1); shot ("LoopEditor");
        }
    }

    std::cout << "\n" << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
