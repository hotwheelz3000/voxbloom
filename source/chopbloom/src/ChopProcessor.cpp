// ChopBloom - audio processor implementation
#include "ChopProcessor.h"
#include "ChopEditor.h"
#include <mutex>
#include "../../third_party/signalsmith/signalsmith-stretch.h"

using APVTS = juce::AudioProcessorValueTreeState;

static const int gridDivs[] = { 4, 8, 16, 32 };
static const int lengths[] = { 8, 16, 32 };

APVTS::ParameterLayout ChopBloomProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto pct = [] (float v, int) { return String (roundToInt (v * 100)) + "%"; };
    auto pctBack = [] (const String& s) { return s.getFloatValue() / 100.0f; };
    auto db = [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
    auto add01 = [&] (const char* id, const char* name, float def) {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0, 1), def,
            AudioParameterFloatAttributes().withStringFromValueFunction (pct).withValueFromStringFunction (pctBack)));
    };
    auto addDb = [&] (const char* id, const char* name, float lo, float hi, float def) {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction (db)));
    };
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { CbID::sliceMode, 1 }, "Slice Mode",
                                                         StringArray { "Transient", "Loudness", "Grid", "Equal" }, 0));
    add01 (CbID::sens, "Sensitivity", 0.6f);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { CbID::count, 1 }, "Slices", 2, 64, 16));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { CbID::grid, 1 }, "Grid",
                                                         StringArray { "1/4", "1/8", "1/16", "1/32" }, 2));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { CbID::keyMatch, 1 }, "Key Match", true));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { CbID::length, 1 }, "Steps",
                                                         StringArray { "8", "16", "32" }, 1));
    add01 (CbID::swing, "Swing", 0.0f);
    add01 (CbID::chance, "Chance", 1.0f);
    add01 (CbID::nudge, "Nudge", 0.0f);
    add01 (CbID::randPitch, "Random Pitch", 0.0f);
    add01 (CbID::tighten, "Tight", 0.0f);
    add01 (CbID::gate, "Gate", 1.0f);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { CbID::pitch, 1 }, "Pitch", -12, 12, 0,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + String (v) + " st"; })));
    {
        StringArray g;
        for (const auto& x : cb::guides) g.add (x.name);
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { CbID::guide, 1 }, "Guide", g, 0));
        StringArray keys { "Auto" };
        for (int k = 0; k < 24; ++k) keys.add (cb::analysis::keyName (k % 12, k >= 12));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { CbID::keyTarget, 1 }, "Key", keys, 0));
    }
    add01 (CbID::crushBits, "Crush Bits", 0.5f);
    add01 (CbID::crushRate, "Crush Rate", 0.2f);
    add01 (CbID::crushTone, "Crush Tone", 0.8f);
    addDb (CbID::crushLevel, "Crush Level", -24, 6, -3);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { CbID::delayDiv, 1 }, "Space Time",
                                                         StringArray { "1/8", "3/16", "1/4", "3/8" }, 2));
    add01 (CbID::feedback, "Space Feedback", 0.3f);
    add01 (CbID::verb, "Space Reverb", 0.4f);
    addDb (CbID::spaceLevel, "Space Level", -24, 6, -4);
    addDb (CbID::volume, "Volume", -24, 6, 0);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { CbID::bpm, 1 }, "Tempo", NormalisableRange<float> (60, 200, 1), 120,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " BPM"; })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { CbID::play, 1 }, "Play", false));
    return { p.begin(), p.end() };
}

ChopBloomProcessor::ChopBloomProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ChopBloom", createLayout())
{
    formats.registerBasicFormats();
    for (auto id : { CbID::sliceMode, CbID::sens, CbID::count, CbID::grid, CbID::keyMatch, CbID::keyTarget })
        apvts.addParameterListener (id, this);
    loopSet = std::make_shared<cb::LoopSet>();
    renderer.startThread();
    applyFactoryPreset (0);
    startTimer (100);
}

ChopBloomProcessor::~ChopBloomProcessor()
{
    for (auto id : { CbID::sliceMode, CbID::sens, CbID::count, CbID::grid, CbID::keyMatch, CbID::keyTarget })
        apvts.removeParameterListener (id, this);
    cancelPendingUpdate();
    stopTimer();
    renderer.signalThreadShouldExit();
    renderer.add ({}); // wake it
    renderer.stopThread (4000);
}

bool ChopBloomProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void ChopBloomProcessor::prepareToPlay (double sampleRate, int block)
{
    engine.setParams (currentParams());
    engine.prepare (sampleRate, block);
    engine.setLoops (getLoops());
    audioPatternVersion = -1;
}

cb::Params ChopBloomProcessor::currentParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    cb::Params p;
    p.length = lengths[juce::jlimit (0, 2, (int) v (CbID::length))];
    p.swing = v (CbID::swing); p.chance = v (CbID::chance); p.nudge = v (CbID::nudge);
    p.randPitch = v (CbID::randPitch); p.tight = v (CbID::tighten); p.gate = v (CbID::gate); p.volumeDb = v (CbID::volume);
    p.crushBits = v (CbID::crushBits); p.crushRate = v (CbID::crushRate); p.crushTone = v (CbID::crushTone);
    p.crushLevelDb = v (CbID::crushLevel);
    p.delayDiv = (int) v (CbID::delayDiv); p.feedback = v (CbID::feedback); p.verb = v (CbID::verb);
    p.spaceLevelDb = v (CbID::spaceLevel);
    p.bpm = v (CbID::bpm);
    p.play = v (CbID::play) > 0.5f;
    return p;
}

void ChopBloomProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    engine.setLoops (std::atomic_load (&loopSet));
    if (patternVersion.load() != audioPatternVersion)
    {
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked()) { engine.setPattern (pattern); audioPatternVersion = patternVersion.load(); }
    }
    int start1, size1, start2, size2;
    auditionFifo.prepareToRead (1, start1, size1, start2, size2);
    if (size1 > 0) engine.audition (auditionQueue[(size_t) start1].first, auditionQueue[(size_t) start1].second);
    auditionFifo.finishedRead (size1);

    auto params = currentParams();
    cb::TimeInfo t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { t.bpm = *b; hostBpm = *b; params.bpm = (float) *b; }
            if (auto q = pos->getPpqPosition()) t.ppq = *q;
            t.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
        }
    if (! t.playing) t.bpm = params.bpm;
    engine.setParams (params);
    engine.process (buffer, midi, t);
    uiStep = engine.currentStep;
    uiLoop = engine.lastLoop;
    uiPos = engine.lastPos;
    uiNote = engine.lastNote;
    midi.clear();
}

// =================================================================== loops
void ChopBloomProcessor::sliceLoop (cb::Loop& l) const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    l.leads.clear();
    l.slices = cb::analysis::slice (*l.original, l.sourceRate, (int) v (CbID::sliceMode), v (CbID::sens),
                                    (int) v (CbID::count), gridDivs[juce::jlimit (0, 3, (int) v (CbID::grid))], l.beats);
}

std::shared_ptr<cb::Loop> ChopBloomProcessor::makeLoop (juce::AudioBuffer<float> audio, double rate, const juce::String& name) const
{
    auto l = std::make_shared<cb::Loop>();
    if (audio.getNumChannels() == 1)
    {
        audio.setSize (2, audio.getNumSamples(), true, false, false);
        audio.copyFrom (1, 0, audio, 0, 0, audio.getNumSamples());
    }
    l->original = std::make_shared<const juce::AudioBuffer<float>> (std::move (audio));
    l->audio = l->original;
    l->sourceRate = rate;
    l->name = name;
    cb::analysis::guessTempo (*l);
    cb::analysis::detectKey (*l);
    sliceLoop (*l);
    return l;
}

void ChopBloomProcessor::publish (std::shared_ptr<cb::LoopSet> set)
{
    for (auto& l : set->loops)
        if (l && l->leads.size() != l->slices.size())
        {
            auto copy = std::make_shared<cb::Loop> (*l);
            cb::analysis::measureSlices (*copy);
            l = copy;
        }
    cb::analysis::matchKeys (*set, apvts.getRawParameterValue (CbID::keyMatch)->load() > 0.5f,
                             (int) apvts.getRawParameterValue (CbID::keyTarget)->load() - 1);
    auto old = std::atomic_exchange (&loopSet, std::shared_ptr<const cb::LoopSet> (set));
    graveyard.push_back (old);
    // anything the audio thread has moved past can go
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end() - 1,
                                     [] (const auto& s) { return s.use_count() <= 1; }), graveyard.end() - 1);
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        clampPattern (pattern, *set);
    }
    ++patternVersion;
    requestRenders();
}

void ChopBloomProcessor::clampPattern (cb::Pattern& p, const cb::LoopSet& set) const
{
    int firstLoop = -1;
    for (int i = 0; i < cb::maxLoops; ++i) if (set.loops[(size_t) i]) { firstLoop = i; break; }
    for (auto& s : p.steps)
    {
        if (firstLoop < 0) { s.loop = 0; s.slice = 0; continue; }
        if (! set.loops[(size_t) juce::jlimit (0, cb::maxLoops - 1, s.loop)]) { s.loop = firstLoop; }
        const int n = set.loops[(size_t) s.loop]->numSlices();
        s.slice = n > 0 ? ((s.slice % n) + n) % n : 0;
    }
}

juce::String ChopBloomProcessor::loadFile (int slot, const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr) return "Couldn't read " + file.getFileName() + ". Use WAV, AIFF, FLAC or MP3.";
    const auto maxLen = (juce::int64) (reader->sampleRate * 60.0);
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    if (len < (int) (reader->sampleRate * 0.1)) return file.getFileName() + " is too short.";
    juce::AudioBuffer<float> audio ((int) juce::jlimit (1u, 2u, reader->numChannels), len);
    reader->read (&audio, 0, len, 0, true, true);
    auto loop = makeLoop (std::move (audio), reader->sampleRate, file.getFileNameWithoutExtension());
    loop->path = file.getFullPathName();
    auto set = std::make_shared<cb::LoopSet> (*getLoops());
    set->loops[(size_t) juce::jlimit (0, cb::maxLoops - 1, slot)] = loop;
    publish (set);
    if (reader->lengthInSamples > maxLen) return "Loaded the first 60 seconds of " + file.getFileName() + ".";
    return {};
}

void ChopBloomProcessor::clearSlot (int slot)
{
    auto set = std::make_shared<cb::LoopSet> (*getLoops());
    set->loops[(size_t) juce::jlimit (0, cb::maxLoops - 1, slot)] = nullptr;
    publish (set);
}

juce::StringArray ChopBloomProcessor::reslice()
{
    juce::StringArray skipped;
    auto set = std::make_shared<cb::LoopSet> (*getLoops());
    for (auto& l : set->loops)
    {
        if (! l) continue;
        if (l->edited) { skipped.add (l->name); continue; }
        auto copy = std::make_shared<cb::Loop> (*l);
        sliceLoop (*copy);
        l = copy;
    }
    publish (set);
    return skipped;
}

void ChopBloomProcessor::changeLoop (int slot, const std::function<void (cb::Loop&)>& change)
{
    auto set = std::make_shared<cb::LoopSet> (*getLoops());
    auto& l = set->loops[(size_t) juce::jlimit (0, cb::maxLoops - 1, slot)];
    if (! l) return;
    auto copy = std::make_shared<cb::Loop> (*l);
    change (*copy);
    l = copy;
    publish (set);
}

void ChopBloomProcessor::resliceLoop (int slot)
{
    changeLoop (slot, [this] (cb::Loop& l) { l.edited = false; sliceLoop (l); });
}

void ChopBloomProcessor::setStretch (int slot, bool on) { changeLoop (slot, [on] (cb::Loop& l) { l.stretch = on; }); }
void ChopBloomProcessor::setKeyOverride (int slot, int key) { changeLoop (slot, [key] (cb::Loop& l) { l.keyOverride = juce::jlimit (-1, 23, key); }); }
void ChopBloomProcessor::setUserShift (int slot, int st) { changeLoop (slot, [st] (cb::Loop& l) { l.userShift = juce::jlimit (-12, 12, st); }); }

void ChopBloomProcessor::setLoopBpm (int slot, double bpm)
{
    changeLoop (slot, [bpm] (cb::Loop& l) {
        l.bpm = juce::jlimit (40.0, 300.0, bpm);
        l.beats = juce::jmax (1, (int) std::round (l.length() / l.sourceRate * l.bpm / 60.0));
    });
}

// =================================================================== stretching
double ChopBloomProcessor::targetBpm() const
{
    const double host = hostBpm.load();
    return host > 0 ? host : (double) apvts.getRawParameterValue (CbID::bpm)->load();
}

void ChopBloomProcessor::RenderThread::add (RenderJob job)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        if (job.original)
        {
            // a newer request for the same slot replaces the waiting one
            queue.erase (std::remove_if (queue.begin(), queue.end(), [&] (const RenderJob& j) { return j.slot == job.slot; }), queue.end());
            queue.push_back (std::move (job));
        }
    }
    wake.signal();
}

std::vector<ChopBloomProcessor::RenderJob> ChopBloomProcessor::RenderThread::takeResults()
{
    const std::lock_guard<std::mutex> g (lock);
    std::vector<RenderJob> out;
    out.swap (done);
    return out;
}

bool ChopBloomProcessor::RenderThread::busy() const
{
    const std::lock_guard<std::mutex> g (lock);
    return working.load() || ! queue.empty() || ! done.empty();
}

void ChopBloomProcessor::RenderThread::run()
{
    while (! threadShouldExit())
    {
        RenderJob job;
        {
            const std::lock_guard<std::mutex> g (lock);
            if (! queue.empty())
            {
                job = queue.front();
                queue.erase (queue.begin());
                working = true;
            }
        }
        if (! job.original) { wake.wait (200); continue; }

        const auto& in = *job.original;
        const int inLen = in.getNumSamples();
        const int outLen = juce::jmax (64, (int) std::round (inLen * job.ratio));
        auto out = std::make_shared<juce::AudioBuffer<float>> (2, outLen);
        out->clear();
        signalsmith::stretch::SignalsmithStretch<float> stretch;
        stretch.presetDefault (2, (float) job.rate);
        stretch.setTransposeSemitones (job.shift);
        const float* inputs[2] = { in.getReadPointer (0), in.getReadPointer (1) };
        float* outputs[2] = { out->getWritePointer (0), out->getWritePointer (1) };
        if (! stretch.exact (inputs, inLen, outputs, outLen))
        {
            // too short to stretch: plain resample keeps it usable
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < outLen; ++i)
                    outputs[c][i] = inputs[c][juce::jlimit (0, inLen - 1, (int) ((juce::int64) i * inLen / outLen))];
        }
        job.result = out;
        {
            const std::lock_guard<std::mutex> g (lock);
            done.push_back (std::move (job));
            working = false;
        }
    }
}

static bool same (double a, double b) { return std::abs (a - b) < 1.0e-4; }

void ChopBloomProcessor::requestRenders()
{
    const auto loops = getLoops();
    const double target = targetBpm();
    for (int i = 0; i < cb::maxLoops; ++i)
    {
        const auto& l = loops->loops[(size_t) i];
        if (! l) { requestedFor[(size_t) i] = nullptr; continue; }
        const double wanted = l->stretch && target > 0 ? l->bpm / target : 1.0;
        const double ratio = juce::jlimit (0.5, 2.0, wanted);
        const bool clamped = wanted < 0.4999 || wanted > 2.0001;
        const float shift = l->totalShift() + globalShift();
        if (same (ratio, l->renderedRatio) && std::abs (shift - l->renderedShift) < 0.01f && l->audio)
        {
            if (clamped != l->clamped) changeLoop (i, [clamped] (cb::Loop& x) { x.clamped = clamped; });
            continue;
        }
        if (requestedFor[(size_t) i] == l->original.get() && same (requested[(size_t) i].first, ratio)
            && std::abs (requested[(size_t) i].second - shift) < 0.01f) continue; // already on its way
        requestedFor[(size_t) i] = l->original.get();
        requested[(size_t) i] = { ratio, shift };
        RenderJob job;
        job.slot = i; job.original = l->original; job.rate = l->sourceRate; job.ratio = ratio; job.shift = shift;
        if (same (ratio, 1.0) && std::abs (shift) < 0.01f)
        {
            job.result = l->original; // nothing to do
            changeLoop (i, [job] (cb::Loop& x) {
                if (x.original == job.original) { x.audio = job.result; x.renderedRatio = 1; x.renderedShift = 0; x.clamped = false; }
            });
            continue;
        }
        renderer.add (std::move (job));
    }
}

void ChopBloomProcessor::collectRenders()
{
    for (auto& job : renderer.takeResults())
    {
        auto loops = getLoops();
        const auto& l = loops->loops[(size_t) job.slot];
        if (! l || l->original != job.original) continue;
        const double target = targetBpm();
        const double ratio = juce::jlimit (0.5, 2.0, l->stretch && target > 0 ? l->bpm / target : 1.0);
        if (! same (ratio, job.ratio) || std::abs (l->totalShift() + globalShift() - job.shift) > 0.01f) continue; // outdated
        const double wanted = l->stretch && target > 0 ? l->bpm / target : 1.0;
        changeLoop (job.slot, [job, wanted] (cb::Loop& x) {
            x.audio = job.result;
            x.renderedRatio = job.ratio;
            x.renderedShift = job.shift;
            x.clamped = wanted < 0.4999 || wanted > 2.0001;
        });
    }
}

bool ChopBloomProcessor::rendersPending() const { return renderer.busy(); }

bool ChopBloomProcessor::waitForRenders (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    requestRenders();
    while (juce::Time::getMillisecondCounter() < end)
    {
        collectRenders();
        if (! renderer.busy()) { collectRenders(); return true; }
        juce::Thread::sleep (5);
    }
    return false;
}

void ChopBloomProcessor::timerCallback()
{
    collectRenders();
    // follow tempo changes once they settle, so dragging the tempo doesn't queue dozens of renders
    const double target = targetBpm();
    if (std::abs (target - pendingTarget) > 0.01) { pendingTarget = target; stableTicks = 0; }
    else if (std::abs (target - lastTarget) > 0.01 && ++stableTicks >= 3) { lastTarget = target; requestRenders(); }
    if (std::abs (globalShift() - lastPitch) > 0.01f) { lastPitch = globalShift(); requestRenders(); }
}

void ChopBloomProcessor::setMarkers (int slot, std::vector<int> starts)
{
    auto set = std::make_shared<cb::LoopSet> (*getLoops());
    auto& l = set->loops[(size_t) juce::jlimit (0, cb::maxLoops - 1, slot)];
    if (! l) return;
    auto copy = std::make_shared<cb::Loop> (*l);
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
    std::vector<int> clean { 0 };
    for (int s : starts)
        if (s > clean.back() + 64 && s < copy->length() - 64 && (int) clean.size() < cb::maxSlices) clean.push_back (s);
    copy->slices = clean;
    copy->leads.clear();
    copy->edited = true;
    l = copy;
    publish (set);
}

void ChopBloomProcessor::splitSlice (int slot, int slice)
{
    auto loops = getLoops();
    const auto& l = loops->loops[(size_t) juce::jlimit (0, cb::maxLoops - 1, slot)];
    if (! l || l->numSlices() >= cb::maxSlices) return;
    const int a = l->sliceStart (slice), b = l->sliceEnd (slice);
    if (b - a < 256) return;
    auto starts = l->slices;
    starts.push_back (cb::analysis::snapToZero (*l->original, (a + b) / 2, 200));
    // steps after the split slice keep pointing at the same audio
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        for (auto& s : pattern.steps) if (s.loop == slot && s.slice > slice) ++s.slice;
    }
    setMarkers (slot, starts);
}

void ChopBloomProcessor::audition (int loop, int slice)
{
    int s1, n1, s2, n2;
    auditionFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) auditionQueue[(size_t) s1] = { loop, slice };
    auditionFifo.finishedWrite (n1);
}

void ChopBloomProcessor::parameterChanged (const juce::String& id, float)
{
    if (ignoreSliceChanges.load() > 0) return;
    (id == CbID::keyMatch ? keyChanged : sliceChanged) = true;
    triggerAsyncUpdate();
}

void ChopBloomProcessor::handleAsyncUpdate()
{
    if (ignoreSliceChanges.load() > 0) return;
    if (sliceChanged.exchange (false))
    {
        const auto skipped = reslice();
        keyChanged = false;
        if (! skipped.isEmpty())
        {
            sliceNotice = "Kept your markers on " + skipped.joinIntoString (", ") + ". Use its tab menu to re-slice it.";
            ++sliceNoticeVersion;
        }
    }
    if (keyChanged.exchange (false)) publish (std::make_shared<cb::LoopSet> (*getLoops()));
}

// =================================================================== pattern
cb::Pattern ChopBloomProcessor::getPattern() const
{
    const juce::SpinLock::ScopedLockType lock (patternLock);
    return pattern;
}

void ChopBloomProcessor::setPattern (const cb::Pattern& p) { setPatternInternal (p, true); currentRhythm = -1; }

void ChopBloomProcessor::setPatternInternal (const cb::Pattern& p, bool recordUndo)
{
    if (recordUndo)
    {
        // quick runs of edits (a slider drag) become one undo step
        const auto now = juce::Time::getMillisecondCounter();
        if (undoStack.empty() || now - lastUndoPush > 350)
        {
            undoStack.push_back (getPattern());
            if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
        }
        lastUndoPush = now;
        redoStack.clear();
    }
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        pattern = p;
        clampPattern (pattern, *getLoops());
    }
    ++patternVersion;
}

void ChopBloomProcessor::setStep (int index, const cb::Step& s)
{
    auto p = getPattern();
    p.steps[(size_t) juce::jlimit (0, cb::maxSteps - 1, index)] = s;
    setPattern (p);
}

void ChopBloomProcessor::randomizeInto (cb::Pattern& p, juce::Random& rng, int what) const
{
    const auto loops = getLoops();
    const int total = loops->totalSlices();
    const int guide = juce::jlimit (0, cb::numGuides - 1, (int) apvts.getRawParameterValue (CbID::guide)->load());
    const char* g = cb::guides[guide].steps;
    // the punchiest third of all slices land on the guide's hits
    std::vector<std::pair<float, int>> byPunch;
    for (int l = 0; l < cb::maxLoops; ++l)
        if (const auto& loop = loops->loops[(size_t) l])
            for (int i = 0; i < loop->numSlices(); ++i)
                byPunch.push_back ({ i < (int) loop->punch.size() ? loop->punch[(size_t) i] : 0.0f, loops->globalIndex (l, i) });
    std::sort (byPunch.begin(), byPunch.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    const int punchy = juce::jmax (1, (int) byPunch.size() / 3);
    std::vector<int> loaded;
    for (int l = 0; l < cb::maxLoops; ++l) if (loops->loops[(size_t) l]) loaded.push_back (l);
    static const int jumps[] = { 0, 0, 0, 12, -12, 7, -5, 5 };

    for (int i = 0; i < cb::maxSteps; ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (s.locked) continue;
        const char gc = g[i % 16];
        const bool hit = guide > 0 && gc == 'x';
        if (what == rndAll || what == rndRhythm)
        {
            const float odds = gc == 'x' ? 1.0f : gc == 'o' ? (guide == 0 ? 0.88f : 0.7f) : 0.25f;
            s.on = (i == 0 && guide == 0) || rng.nextFloat() < odds;
            const float rr = rng.nextFloat() * (guide == 4 ? 0.5f : 1.0f); // Trap rolls more
            s.ratchet = hit ? 1 : rr < 0.02f ? 4 : rr < 0.06f ? 3 : rr < 0.14f ? 2 : 1;
        }
        if (total > 0 && what == rndAll)
        {
            loops->locate (hit && ! byPunch.empty() ? byPunch[(size_t) rng.nextInt (punchy)].second : rng.nextInt (total), s.loop, s.slice);
            s.reverse = ! hit && rng.nextFloat() < 0.06f;
            s.pitch = 0; s.fade = 0; s.fadeIn = 0;
        }
        else if (total > 0 && what == rndSlices)
        {
            if (const auto& l = loops->loops[(size_t) juce::jlimit (0, 3, s.loop)]) s.slice = rng.nextInt (juce::jmax (1, l->numSlices()));
        }
        else if (total > 0 && what == rndSamples && ! loaded.empty())
        {
            const auto& from = loops->loops[(size_t) juce::jlimit (0, 3, s.loop)];
            int to = loaded[(size_t) rng.nextInt ((int) loaded.size())];
            if (loaded.size() > 1) while (to == s.loop) to = loaded[(size_t) rng.nextInt ((int) loaded.size())];
            const int oldN = from ? juce::jmax (1, from->numSlices()) : 1, newN = juce::jmax (1, loops->loops[(size_t) to]->numSlices());
            s.slice = juce::jlimit (0, newN - 1, s.slice * newN / oldN);
            s.loop = to;
        }
        else if (what == rndPitch) s.pitch = jumps[rng.nextInt (8)];
        else if (what == rndRatchets) { const float rr = rng.nextFloat(); s.ratchet = rr < 0.1f ? 4 : rr < 0.25f ? 3 : rr < 0.5f ? 2 : 1; }
    }
    if (what == rndAll || what == rndRhythm) p.seed = (juce::uint32) rng.nextInt();
}

void ChopBloomProcessor::randomize (int what)
{
    auto p = getPattern();
    randomizeInto (p, juce::Random::getSystemRandom(), what);
    setPattern (p);
}

void ChopBloomProcessor::clearPart (int what)
{
    auto p = getPattern();
    for (auto& s : p.steps)
    {
        if (s.locked) continue;
        switch (what)
        {
            case clrPitch:    s.pitch = 0; break;
            case clrRatchets: s.ratchet = 1; break;
            case clrFades:    s.fade = 0; s.fadeIn = 0; break;
            case clrBuses:    s.bus = 0; break;
            case clrReverse:  s.reverse = false; break;
            default:          s.on = true; break;
        }
    }
    setPattern (p);
}

void ChopBloomProcessor::applyRhythm (int index)
{
    index = juce::jlimit (0, cb::numRhythms - 1, index);
    const char* r = cb::rhythms[index].steps;
    auto p = getPattern();
    for (int i = 0; i < cb::maxSteps; ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (s.locked) continue;
        const char c = r[i % 16];
        s.on = c != '.';
        s.ratchet = (c >= '2' && c <= '4') ? c - '0' : 1;
        s.reverse = c == 'r';
        s.fade = c == 'f' ? 0.6f : 0.0f;
        s.fadeIn = c == 'i' ? 0.6f : 0.0f;
    }
    setPattern (p);
    currentRhythm = index;
}

void ChopBloomProcessor::clearAll()
{
    publish (std::make_shared<cb::LoopSet>());
    cb::Pattern p;
    for (int i = 0; i < cb::maxSteps; ++i) p.steps[(size_t) i].slice = i;
    setPattern (p);
}

bool ChopBloomProcessor::undo()
{
    if (undoStack.empty()) return false;
    redoStack.push_back (getPattern());
    setPatternInternal (undoStack.back(), false);
    undoStack.pop_back();
    currentRhythm = -1;
    return true;
}

bool ChopBloomProcessor::redo()
{
    if (redoStack.empty()) return false;
    undoStack.push_back (getPattern());
    setPatternInternal (redoStack.back(), false);
    redoStack.pop_back();
    currentRhythm = -1;
    return true;
}

float ChopBloomProcessor::globalShift() const { return apvts.getRawParameterValue (CbID::pitch)->load(); }

juce::String ChopBloomProcessor::songKey() const
{
    int key = -1;
    bool minor = false;
    const int chosen = (int) apvts.getRawParameterValue (CbID::keyTarget)->load() - 1;
    if (chosen >= 0 && apvts.getRawParameterValue (CbID::keyMatch)->load() > 0.5f) { key = chosen % 12; minor = chosen >= 12; }
    else
        for (const auto& l : getLoops()->loops)
            if (l && l->effectiveKey() >= 0)
            {
                key = l->effectiveKey() + juce::roundToInt (l->totalShift());
                minor = l->effectiveMinor();
                break;
            }
    if (key < 0) return "No key";
    key = ((key + juce::roundToInt (globalShift())) % 12 + 12) % 12;
    auto name = cb::analysis::keyName (key, false);
    return name + (minor ? " min" : " maj");
}

void ChopBloomProcessor::inOrder()
{
    auto p = getPattern();
    auto loops = getLoops();
    const int total = loops->totalSlices();
    for (int i = 0; i < cb::maxSteps; ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (s.locked) continue;
        const int bus = s.bus;
        s = cb::Step{};
        s.bus = bus;
        if (total > 0) loops->locate (i % total, s.loop, s.slice);
    }
    setPattern (p);
}

void ChopBloomProcessor::setAllLocks (bool locked)
{
    auto p = getPattern();
    for (auto& s : p.steps) s.locked = locked;
    setPattern (p);
}

// =================================================================== presets
void ChopBloomProcessor::setCurrentProgram (int index)
{
    if (index >= 0 && index < cb::numFactoryPresets()) applyFactoryPreset (index);
}

const juce::String ChopBloomProcessor::getProgramName (int index)
{
    return index >= 0 && index < cb::numFactoryPresets() ? cb::factoryPresets()[(size_t) index].name : "";
}

void ChopBloomProcessor::applyFactoryPreset (int index)
{
    index = juce::jlimit (0, cb::numFactoryPresets() - 1, index);
    const auto& f = cb::factoryPresets()[(size_t) index];
    ++ignoreSliceChanges;
    auto set = [this] (const char* id, float v) {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    set (CbID::sliceMode, (float) f.sliceMode); set (CbID::count, (float) f.count);
    set (CbID::grid, (float) (f.gridDiv == 4 ? 0 : f.gridDiv == 8 ? 1 : f.gridDiv == 32 ? 3 : 2));
    set (CbID::length, (float) (f.length == 8 ? 0 : f.length == 32 ? 2 : 1));
    set (CbID::sens, f.sens); set (CbID::swing, f.swing); set (CbID::chance, f.chance); set (CbID::nudge, f.nudge);
    set (CbID::randPitch, f.randPitch); set (CbID::tighten, f.tight); set (CbID::gate, f.gate);
    set (CbID::guide, (float) f.guide);
    set (CbID::crushBits, f.crushBits); set (CbID::crushRate, f.crushRate); set (CbID::crushTone, f.crushTone);
    set (CbID::crushLevel, (float) f.crushLevel);
    set (CbID::delayDiv, (float) f.delayDiv); set (CbID::feedback, f.feedback); set (CbID::verb, f.verb);
    set (CbID::spaceLevel, (float) f.spaceLevel);

    currentProgram = index;
    currentPresetName = f.name;
    --ignoreSliceChanges;
    sliceChanged = keyChanged = false;
    cancelPendingUpdate();
    if (! getLoops()->isEmpty())
    {
        const auto skipped = reslice();
        if (! skipped.isEmpty())
        {
            sliceNotice = "Kept your markers on " + skipped.joinIntoString (", ") + ". Use its tab menu to re-slice it.";
            ++sliceNoticeVersion;
        }
    }
    applyPatternLayout (f);
}

// The preset's step layout on whatever loops are loaded: in order or a seeded shuffle, then bus routing.
void ChopBloomProcessor::applyPatternLayout (const cb::FactoryPreset& f)
{
    const auto loops = getLoops();
    cb::Pattern p;
    const int total = loops->totalSlices();
    juce::Random rng ((juce::int64) f.seed);
    for (int i = 0; i < cb::maxSteps; ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (total > 0) loops->locate (i % total, s.loop, s.slice);
        else s.slice = i;
    }
    if (f.rhythm != -2 && total > 0) randomizeInto (p, rng, rndAll);
    p.seed = f.seed;
    for (int i = 0; i < cb::maxSteps; ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (f.crushEvery > 0 && i % f.crushEvery == f.crushEvery - 1) s.bus = 1;
        if (f.spaceEvery > 0 && i % f.spaceEvery == f.spaceEvery - 1) s.bus = 2;
    }
    setPattern (p);
    if (f.rhythm >= 0) applyRhythm (f.rhythm);
}

juce::File ChopBloomProcessor::getShareFolder()
{
    auto d = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("ChopBloom Shared");
    d.createDirectory();
    return d;
}

// A share file is the whole kit: loops (FLAC), markers, sequence and every setting.
juce::File ChopBloomProcessor::saveShareFile (const juce::String& name, juce::String& problem)
{
    waitForRenders (5000);
    if (getLoops()->isEmpty()) { problem = "Load a loop first."; return {}; }
    auto state = captureState (true);
    state.setProperty ("presetName", name, nullptr);
    const auto f = getShareFolder().getNonexistentChildFile (juce::File::createLegalFileName (name.isEmpty() ? "ChopBloom Kit" : name), ".cbshare");
    juce::FileOutputStream out (f);
    if (! out.openedOk()) { problem = "Couldn't write " + f.getFullPathName(); return {}; }
    juce::GZIPCompressorOutputStream zip (out, 6);
    state.writeToStream (zip);
    zip.flush();
    return f;
}

bool ChopBloomProcessor::loadShareFile (const juce::File& f)
{
    juce::FileInputStream in (f);
    if (! in.openedOk()) return false;
    juce::GZIPDecompressorInputStream unzip (in);
    auto state = juce::ValueTree::readFromStream (unzip);
    if (! state.isValid() || state.getType().toString() != "ChopBloomState") return false;
    restoreState (state, true);
    currentPresetName = f.getFileNameWithoutExtension();
    return true;
}

juce::File ChopBloomProcessor::getUserPresetFolder()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("Hotwheelz Audio").getChildFile ("ChopBloom").getChildFile ("Presets");
    d.createDirectory();
    return d;
}

juce::Array<juce::File> ChopBloomProcessor::getUserPresets() const
{
    auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.cbpreset");
    files.sort();
    return files;
}

bool ChopBloomProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto s = captureState (false); // sound settings and steps; your loops stay in the project
    s.setProperty ("presetName", clean, nullptr);
    auto xml = s.createXml();
    if (! xml || ! xml->writeTo (getUserPresetFolder().getChildFile (clean + ".cbpreset"))) return false;
    currentPresetName = clean;
    return true;
}

bool ChopBloomProcessor::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (! xml) return false;
    auto s = juce::ValueTree::fromXml (*xml);
    if (! s.hasType ("ChopBloomState")) return false;
    restoreState (s, false);
    currentPresetName = file.getFileNameWithoutExtension();
    return true;
}

// =================================================================== state
juce::ValueTree ChopBloomProcessor::captureState (bool includeLoops)
{
    juce::ValueTree s ("ChopBloomState");
    s.setProperty ("version", 1, nullptr);
    s.setProperty ("presetName", currentPresetName, nullptr);
    s.setProperty ("dragBars", dragBars, nullptr);
    s.appendChild (apvts.copyState(), nullptr);

    const auto p = getPattern();
    juce::ValueTree pt ("Pattern");
    pt.setProperty ("seed", (juce::int64) p.seed, nullptr);
    for (const auto& st : p.steps)
    {
        juce::ValueTree x ("Step");
        x.setProperty ("loop", st.loop, nullptr); x.setProperty ("slice", st.slice, nullptr);
        x.setProperty ("on", st.on, nullptr); x.setProperty ("locked", st.locked, nullptr);
        x.setProperty ("reverse", st.reverse, nullptr); x.setProperty ("ratchet", st.ratchet, nullptr);
        x.setProperty ("pitch", st.pitch, nullptr); x.setProperty ("fade", st.fade, nullptr);
        x.setProperty ("fadeIn", st.fadeIn, nullptr);
        x.setProperty ("bus", st.bus, nullptr);
        pt.appendChild (x, nullptr);
    }
    s.appendChild (pt, nullptr);

    if (! includeLoops) return s;
    juce::ValueTree lt ("Loops");
    const auto loops = getLoops();
    for (int i = 0; i < cb::maxLoops; ++i)
    {
        const auto& l = loops->loops[(size_t) i];
        if (! l) continue;
        juce::ValueTree x ("Loop");
        x.setProperty ("slot", i, nullptr);
        x.setProperty ("name", l->name, nullptr);
        x.setProperty ("path", l->path, nullptr);
        x.setProperty ("bpm", l->bpm, nullptr);
        x.setProperty ("beats", l->beats, nullptr);
        x.setProperty ("key", l->key, nullptr);
        x.setProperty ("minor", l->minor, nullptr);
        x.setProperty ("keyOverride", l->keyOverride, nullptr);
        x.setProperty ("userShift", l->userShift, nullptr);
        x.setProperty ("stretch", l->stretch, nullptr);
        x.setProperty ("edited", l->edited, nullptr);
        juce::StringArray starts;
        for (int st : l->slices) starts.add (juce::String (st));
        x.setProperty ("slices", starts.joinIntoString (","), nullptr);
        if (l->original)
        {
            // keep the user's audio with the project, compressed losslessly
            juce::MemoryBlock mb;
            juce::FlacAudioFormat flac;
            auto stream = std::make_unique<juce::MemoryOutputStream> (mb, false);
            if (auto* w = flac.createWriterFor (stream.get(), l->sourceRate, 2, 24, {}, 0))
            {
                stream.release();
                std::unique_ptr<juce::AudioFormatWriter> writer (w);
                writer->writeFromAudioSampleBuffer (*l->original, 0, l->length());
                writer.reset();
                x.setProperty ("audio", mb, nullptr);
                x.setProperty ("rate", l->sourceRate, nullptr);
            }
        }
        lt.appendChild (x, nullptr);
    }
    s.appendChild (lt, nullptr);
    return s;
}

void ChopBloomProcessor::restoreState (const juce::ValueTree& s, bool includeLoops)
{
    ++ignoreSliceChanges;
    const auto params = s.getChildWithName (apvts.state.getType());
    if (params.isValid()) apvts.replaceState (params);
    dragBars = juce::jlimit (1, 8, (int) s.getProperty ("dragBars", 2));

    auto set = std::make_shared<cb::LoopSet>();
    if (! includeLoops) set = std::make_shared<cb::LoopSet> (*getLoops());
    for (const auto& x : includeLoops ? s.getChildWithName ("Loops") : juce::ValueTree())
    {
        const int slot = juce::jlimit (0, cb::maxLoops - 1, (int) x.getProperty ("slot"));
        std::shared_ptr<cb::Loop> l;
        if (auto* mb = x.getProperty ("audio").getBinaryData(); mb != nullptr && mb->getSize() > 0)
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (*mb, false), true));
            if (r)
            {
                juce::AudioBuffer<float> a (2, (int) r->lengthInSamples);
                r->read (&a, 0, (int) r->lengthInSamples, 0, true, true);
                l = makeLoop (std::move (a), r->sampleRate, x.getProperty ("name").toString());
            }
        }
        else if (juce::File f (x.getProperty ("path").toString()); f.existsAsFile())
        {
            std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
            if (r)
            {
                const int len = (int) juce::jmin (r->lengthInSamples, (juce::int64) (r->sampleRate * 60));
                juce::AudioBuffer<float> a ((int) juce::jlimit (1u, 2u, r->numChannels), len);
                r->read (&a, 0, len, 0, true, true);
                l = makeLoop (std::move (a), r->sampleRate, x.getProperty ("name").toString());
            }
        }
        if (! l) continue;
        l->path = x.getProperty ("path").toString();
        l->bpm = x.getProperty ("bpm", l->bpm);
        l->beats = x.getProperty ("beats", l->beats);
        l->key = x.getProperty ("key", l->key);
        l->minor = x.getProperty ("minor", l->minor);
        l->keyOverride = juce::jlimit (-1, 23, (int) x.getProperty ("keyOverride", -1));
        l->userShift = juce::jlimit (-12, 12, (int) x.getProperty ("userShift", 0));
        l->stretch = x.getProperty ("stretch", true);
        l->edited = x.getProperty ("edited", false);
        std::vector<int> starts;
        for (auto& t : juce::StringArray::fromTokens (x.getProperty ("slices").toString(), ",", ""))
            if (t.isNotEmpty()) starts.push_back (t.getIntValue());
        if (! starts.empty() && starts.front() == 0 && starts.back() < l->length()) { l->slices = starts; l->leads.clear(); }
        set->loops[(size_t) slot] = l;
    }
    if (includeLoops) publish (set);
    else if (! set->isEmpty())
    {
        // a settings-only preset brings its slicing settings to the loaded loops
        cancelPendingUpdate();
        reslice();
    }

    cb::Pattern p;
    const auto pt = s.getChildWithName ("Pattern");
    p.seed = (juce::uint32) (juce::int64) pt.getProperty ("seed", 1);
    for (int i = 0; i < juce::jmin (cb::maxSteps, pt.getNumChildren()); ++i)
    {
        const auto x = pt.getChild (i);
        auto& st = p.steps[(size_t) i];
        st.loop = x.getProperty ("loop", 0); st.slice = x.getProperty ("slice", 0);
        st.on = x.getProperty ("on", true); st.locked = x.getProperty ("locked", false);
        st.reverse = x.getProperty ("reverse", false);
        st.ratchet = juce::jlimit (1, 4, (int) x.getProperty ("ratchet", 1));
        st.pitch = juce::jlimit (-12, 12, (int) x.getProperty ("pitch", 0));
        st.fade = juce::jlimit (0.0f, 1.0f, (float) x.getProperty ("fade", 0.0f));
        st.fadeIn = juce::jlimit (0.0f, 1.0f, (float) x.getProperty ("fadeIn", 0.0f));
        st.bus = juce::jlimit (0, 2, (int) x.getProperty ("bus", 0));
    }
    setPattern (p);
    currentPresetName = s.getProperty ("presetName", "Untitled").toString();
    cancelPendingUpdate();
    sliceChanged = keyChanged = false;
    --ignoreSliceChanges;
}

void ChopBloomProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = captureState (true);
    s.setProperty ("editorW", editorWidth, nullptr);
    s.setProperty ("program", currentProgram, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}

void ChopBloomProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto s = juce::ValueTree::fromXml (*xml);
        if (! s.hasType ("ChopBloomState")) return;
        restoreState (s, true);
        editorWidth = juce::jlimit (800, 2400, (int) s.getProperty ("editorW", 1180));
        currentProgram = juce::jlimit (0, cb::numFactoryPresets() - 1, (int) s.getProperty ("program", 0));
    }
}

// =================================================================== export
juce::File ChopBloomProcessor::getRenderFolder()
{
    auto d = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("ChopBloom Renders");
    d.createDirectory();
    return d;
}

juce::File ChopBloomProcessor::renderToFile (int bars, juce::String& problem)
{
    waitForRenders (10000);
    auto loops = getLoops();
    if (loops->isEmpty()) { problem = "Load a loop first."; return {}; }
    const double rate = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    auto params = currentParams();
    const double bpm = hostBpm.load() > 0 ? hostBpm.load() : (double) params.bpm;
    params.bpm = (float) bpm;
    params.play = false;
    cb::Engine e;
    e.setParams (params);
    e.prepare (rate, 512);
    e.setLoops (loops);
    e.setPattern (getPattern());

    bars = juce::jlimit (1, 16, bars);
    const int body = (int) std::round (bars * 4 * 60.0 / bpm * rate);
    const int tail = (int) (rate * 4.0);
    juce::AudioBuffer<float> out (2, body + tail);
    juce::MidiBuffer none;
    for (int pos = 0; pos < out.getNumSamples(); pos += 512)
    {
        const int n = juce::jmin (512, out.getNumSamples() - pos);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
        cb::TimeInfo t;
        t.playing = pos < body; // the pattern stops at the end, effects keep ringing
        t.bpm = bpm;
        t.ppq = pos * bpm / 60.0 / rate;
        e.process (view, none, t);
    }
    // trim the silent end of the tail
    int end = out.getNumSamples();
    while (end > body && out.getMagnitude (end - 256 > 0 ? end - 256 : 0, juce::jmin (256, end)) < 0.0003f) end -= 256;
    end = juce::jmax (body, end);

    auto file = getRenderFolder().getChildFile ("ChopBloom " + juce::String (juce::roundToInt (bpm)) + "bpm "
                                                 + juce::String (bars) + (bars == 1 ? " bar " : " bars ")
                                                 + juce::Time::getCurrentTime().formatted ("%H%M%S") + ".wav")
                    .getNonexistentSibling();
    juce::WavAudioFormat wav;
    auto stream = std::make_unique<juce::FileOutputStream> (file);
    if (! stream->openedOk()) { problem = "Couldn't write to " + getRenderFolder().getFullPathName(); return {}; }
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (stream.get(), rate, 2, 24, {}, 0));
    if (! w) { problem = "Couldn't create the WAV file."; return {}; }
    stream.release();
    w->writeFromAudioSampleBuffer (out, 0, end);
    return file;
}

juce::AudioProcessorEditor* ChopBloomProcessor::createEditor() { return new ChopBloomEditor (*this); }

#if ! CHOPBLOOM_TEST_BUILD
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChopBloomProcessor(); }
#endif
