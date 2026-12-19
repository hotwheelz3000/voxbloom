// VoxBloom - audio processor implementation
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace vb;

static const juce::StringArray bassModes   { "Low 80", "Mid 160", "High 320" };
static const juce::StringArray trebleModes { "Bite 3k", "Air 8k", "Silk 12k" };
static const juce::StringArray compModes   { "Push", "Spank", "Roll" };
static const juce::StringArray dblModes    { "Tight", "Wide" };
static const juce::StringArray revTypes    { "Room", "Plate", "Hall" };
static const juce::StringArray dlyTypes    { "Slap", "1/8", "1/4", "Dot 1/8" };

static const char* paramOrder[] = { ParamID::bass, ParamID::bassMode, ParamID::treble, ParamID::trebleMode,
                                    ParamID::compress, ParamID::compMode, ParamID::deess, ParamID::doubler,
                                    ParamID::dblMode, ParamID::reverb, ParamID::reverbType, ParamID::delay,
                                    ParamID::delayType, ParamID::input, ParamID::mix, ParamID::output };
enum { P_BASS, P_BASSMODE, P_TREB, P_TREBMODE, P_COMP, P_COMPMODE, P_DEESS, P_DBL, P_DBLMODE,
       P_REV, P_REVTYPE, P_DLY, P_DLYTYPE, P_IN, P_MIX, P_OUT };

juce::AudioProcessorValueTreeState::ParameterLayout VoxBloomProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    auto dbAttr = AudioParameterFloatAttributes().withLabel ("dB")
        .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; });
    auto amtAttr = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return String (v, 1); });
    auto pctAttr = AudioParameterFloatAttributes().withLabel ("%")
        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + "%"; });

    auto f = [&] (const char* id, const char* name, float lo, float hi, float def, const AudioParameterFloatAttributes& a, float step = 0.01f)
    { ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def, a)); };
    auto c = [&] (const char* id, const char* name, const StringArray& items, int def)
    { ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    f (ParamID::bass,     "Bass",     -12.0f, 12.0f, 0.0f, dbAttr);
    c (ParamID::bassMode, "Bass Mode", bassModes, 1);
    f (ParamID::treble,   "Treble",   -12.0f, 12.0f, 0.0f, dbAttr);
    c (ParamID::trebleMode, "Treble Mode", trebleModes, 1);
    f (ParamID::compress, "Compress", 0.0f, 10.0f, 0.0f, amtAttr);
    c (ParamID::compMode, "Compress Mode", compModes, 1);
    f (ParamID::deess,    "De-Ess",   0.0f, 10.0f, 0.0f, amtAttr);
    f (ParamID::doubler,  "Doubler",  0.0f, 10.0f, 0.0f, amtAttr);
    c (ParamID::dblMode,  "Doubler Mode", dblModes, 0);
    f (ParamID::reverb,   "Reverb",   0.0f, 10.0f, 0.0f, amtAttr);
    c (ParamID::reverbType, "Reverb Type", revTypes, 1);
    f (ParamID::delay,    "Delay",    0.0f, 10.0f, 0.0f, amtAttr);
    c (ParamID::delayType, "Delay Type", dlyTypes, 0);
    f (ParamID::input,    "Input",    -18.0f, 18.0f, 0.0f, dbAttr);
    f (ParamID::mix,      "Mix",      0.0f, 100.0f, 100.0f, pctAttr, 0.1f);
    f (ParamID::output,   "Output",   -18.0f, 12.0f, 0.0f, dbAttr);

    return { ps.begin(), ps.end() };
}

VoxBloomProcessor::VoxBloomProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VoxBloom", createLayout())
{
    for (int i = 0; i < 16; ++i)
        p[i] = apvts.getRawParameterValue (paramOrder[i]);
    abStore[0] = captureState();
    abStore[1] = captureState();
}

bool VoxBloomProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void VoxBloomProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    const int n = juce::jmax (samplesPerBlock, 32);
    work.setSize (2, n); revBuf.setSize (2, n); dryBuf.setSize (2, n);

    for (int c = 0; c < 2; ++c)
    {
        bassF[c].reset(); trebF[c].reset(); deessShelf[c].reset(); revHP[c].reset(); dlyLP[c].reset(); dlyHP[c].reset(); dblHP[c].reset();
        deessShelf[c].set (1, 0, 0, 1, 0, 0);
        revHP[c].highPass (fs, 220.0);
        dlyLP[c].lowPass (fs, 5200.0);
        dlyHP[c].highPass (fs, 180.0);
        dblHP[c].highPass (fs, 150.0);
        dblLine[c].prepare ((int) (fs * 0.05) + 8);
        dlyLine[c].prepare ((int) (fs * 2.5) + 8);
    }
    deessSC.reset(); deessSC.bandPass (fs, 7000.0, 1.1);
    deessAtt = envCoeff (fs, 0.5); deessRel = envCoeff (fs, 60.0); deessEnv = 0; deessAppliedDb = 0; deessCounter = 0;
    comp.reset();
    reverbUnit.setSampleRate (fs); reverbUnit.reset();
    dlySmoothSamples = 0;

    auto init = [&] (juce::SmoothedValue<float>& s, float v, double sec) { s.reset (fs, sec); s.setCurrentAndTargetValue (v); };
    init (inG, dbToGain (p[P_IN]->load()), 0.05);
    init (outG, dbToGain (p[P_OUT]->load()), 0.05);
    init (mixS, p[P_MIX]->load() * 0.01f, 0.05);
    init (revLvl, 0, 0.05); init (dlyLvl, 0, 0.05); init (dblLvl, 0, 0.05);
    init (bassDb, p[P_BASS]->load(), 0.04); init (trebDb, p[P_TREB]->load(), 0.04);

    lastBassDb = lastTrebDb = 1000; lastBassMode = lastTrebMode = lastCompMode = lastRevType = -1; lastComp = -1;
    updateCoefficients (true);
}

void VoxBloomProcessor::updateCoefficients (bool force)
{
    static const double bassF0[] = { 80.0, 160.0, 320.0 };
    static const double trebF0[] = { 3000.0, 8000.0, 12000.0 };
    const int bm = (int) p[P_BASSMODE]->load(), tm = (int) p[P_TREBMODE]->load();
    const float bd = bassDb.getCurrentValue(), td = trebDb.getCurrentValue();

    if (force || bm != lastBassMode || std::abs (bd - lastBassDb) > 1.0e-3f)
    {
        for (auto& b : bassF) b.lowShelf (fs, bassF0[bm], bd);
        lastBassMode = bm; lastBassDb = bd;
    }
    if (force || tm != lastTrebMode || std::abs (td - lastTrebDb) > 1.0e-3f)
    {
        const double f0 = juce::jmin (trebF0[tm], fs * 0.42);
        for (auto& b : trebF) b.highShelf (fs, f0, td);
        lastTrebMode = tm; lastTrebDb = td;
    }

    const int cm = (int) p[P_COMPMODE]->load();
    const float ca = p[P_COMP]->load();
    if (force || cm != lastCompMode || ca != lastComp)
    {
        comp.configure (fs, ca * 0.1f, cm);
        lastCompMode = cm; lastComp = ca;
    }

    const int rt = (int) p[P_REVTYPE]->load();
    if (force || rt != lastRevType)
    {
        static const float size[] = { 0.40f, 0.64f, 0.88f };
        static const float damp[] = { 0.55f, 0.22f, 0.40f };
        juce::Reverb::Parameters rp;
        rp.roomSize = size[rt]; rp.damping = damp[rt];
        rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = 1.0f; rp.freezeMode = 0.0f;
        reverbUnit.setParameters (rp);
        lastRevType = rt;
    }
}

void VoxBloomProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    if (n == 0) return;
    if (work.getNumSamples() < n) { work.setSize (2, n, false, false, true); revBuf.setSize (2, n, false, false, true); dryBuf.setSize (2, n, false, false, true); }

    // ---- gather input as stereo
    for (int c = 0; c < 2; ++c)
    {
        const int src = juce::jmin (c, juce::jmax (numIn - 1, 0));
        if (numIn > 0) work.copyFrom (c, 0, buffer, src, 0, n); else work.clear (c, 0, n);
        dryBuf.copyFrom (c, 0, work, c, 0, n);
    }

    // ---- targets
    inG.setTargetValue (dbToGain (p[P_IN]->load()));
    outG.setTargetValue (dbToGain (p[P_OUT]->load()));
    mixS.setTargetValue (p[P_MIX]->load() * 0.01f);
    bassDb.setTargetValue (p[P_BASS]->load());
    trebDb.setTargetValue (p[P_TREB]->load());
    const float revA = p[P_REV]->load() * 0.1f, dlyA = p[P_DLY]->load() * 0.1f, dblA = p[P_DBL]->load() * 0.1f;
    revLvl.setTargetValue (std::pow (revA, 1.5f) * 0.30f);
    dlyLvl.setTargetValue (std::pow (dlyA, 1.5f) * 0.60f);
    dblLvl.setTargetValue (dblA * 0.62f);

    // EQ smoothing: advance per block, recompute coefficients when moving
    bassDb.skip (n); trebDb.skip (n);
    updateCoefficients (false);

    // de-esser threshold
    const float deA = p[P_DEESS]->load() * 0.1f;
    const float deThreshDb = -8.0f - 32.0f * deA;

    // doubler setup
    const int dm = (int) p[P_DBLMODE]->load();
    const float baseMs[2][2] = { { 9.0f, 13.5f }, { 15.0f, 22.0f } };
    const float depthMs[2] = { 0.7f, 1.8f };
    const double rate[2][2] = { { 0.21, 0.29 }, { 0.12, 0.17 } };

    // delay setup (tempo synced)
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) bpm = juce::jlimit (30.0, 300.0, *b);
    const int dt = (int) p[P_DLYTYPE]->load();
    const double beat = 60.0 / bpm;
    const double dSec[] = { 0.095, beat * 0.5, beat, beat * 0.75 };
    const float targetDly = (float) juce::jmin (dSec[dt] * fs, fs * 2.4);
    const float fb[] = { 0.10f, 0.36f, 0.40f, 0.38f };
    const bool pingPong = (dt == 1 || dt == 3);
    if (dlySmoothSamples <= 0) dlySmoothSamples = targetDly;
    const float glide = 1.0f - envCoeff (fs, 60.0);

    float inPk = 0, outPk = 0, maxGr = 0, maxDe = 0;
    float* L = work.getWritePointer (0);
    float* R = work.getWritePointer (1);
    float* rvL = revBuf.getWritePointer (0);
    float* rvR = revBuf.getWritePointer (1);

    for (int i = 0; i < n; ++i)
    {
        const float g = inG.getNextValue();
        float l = L[i] * g, r = R[i] * g;
        inPk = juce::jmax (inPk, std::abs (l), std::abs (r));

        // tone
        l = trebF[0].process (bassF[0].process (l));
        r = trebF[1].process (bassF[1].process (r));

        // compressor (linked)
        const float cg = comp.computeGain (juce::jmax (std::abs (l), std::abs (r)));
        l *= cg; r *= cg;
        maxGr = juce::jmin (maxGr, comp.lastGrDb);

        // de-esser: dynamic high shelf (exactly flat when not reducing)
        {
            const float sc = std::abs (deessSC.process (0.5f * (l + r)));
            deessEnv = sc > deessEnv ? deessAtt * deessEnv + (1 - deessAtt) * sc : deessRel * deessEnv + (1 - deessRel) * sc;
            if (--deessCounter <= 0)
            {
                deessCounter = 16;
                float grDb = 0;
                if (deA > 0.0f)
                {
                    const float over = gainToDb (deessEnv) - deThreshDb;
                    if (over > 0) grDb = juce::jmax (-14.0f, -over * 0.8f);
                }
                if (std::abs (grDb - deessAppliedDb) > 0.05f)
                {
                    deessAppliedDb = grDb;
                    if (grDb > -0.05f) for (auto& b : deessShelf) b.set (1, 0, 0, 1, 0, 0);
                    else for (auto& b : deessShelf) b.highShelf (fs, 5200.0, grDb, 1.0);
                }
            }
            maxDe = juce::jmin (maxDe, deessAppliedDb);
            l = deessShelf[0].process (l);
            r = deessShelf[1].process (r);
        }

        // doubler (two modulated voices, panned L/R)
        {
            const float lvl = dblLvl.getNextValue();
            const float mono = 0.5f * (l + r);
            dblLine[0].push (dblHP[0].process (mono));
            dblLine[1].push (dblHP[1].process (mono));
            float v[2];
            for (int k = 0; k < 2; ++k)
            {
                dblPhase[k] += rate[dm][k] / fs;
                if (dblPhase[k] >= 1.0) dblPhase[k] -= 1.0;
                const float ms = baseMs[dm][k] + depthMs[dm] * (float) std::sin (2.0 * kPi * dblPhase[k]);
                v[k] = dblLine[k].read (ms * 0.001f * (float) fs);
            }
            l += lvl * (0.85f * v[0] - 0.15f * v[1]);
            r += lvl * (0.85f * v[1] - 0.15f * v[0]);
        }

        // delay send
        {
            const float lvl = dlyLvl.getNextValue();
            dlySmoothSamples += glide * (targetDly - dlySmoothSamples);
            const float dL = dlyLine[0].read (dlySmoothSamples);
            const float dR = dlyLine[1].read (dlySmoothSamples);
            const float fL = dlyHP[0].process (dlyLP[0].process (pingPong ? dR : dL)) * fb[dt];
            const float fR = dlyHP[1].process (dlyLP[1].process (pingPong ? dL : dR)) * fb[dt];
            const float sendL = pingPong ? 0.5f * (l + r) : l;
            dlyLine[0].push (std::tanh (sendL + fL));
            dlyLine[1].push (std::tanh ((pingPong ? 0.0f : r) + fR));
            rvL[i] = l; rvR[i] = r; // reverb send is the pre-delay vocal
            l += lvl * dL; r += lvl * dR;
        }

        L[i] = l; R[i] = r;
    }

    // reverb (block based)
    for (int i = 0; i < n; ++i) { rvL[i] = revHP[0].process (rvL[i]); rvR[i] = revHP[1].process (rvR[i]); }
    reverbUnit.processStereo (rvL, rvR, n);

    const float* dL = dryBuf.getReadPointer (0);
    const float* dR = dryBuf.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float rl = revLvl.getNextValue();
        const float m = mixS.getNextValue(), og = outG.getNextValue();
        float l = (L[i] + rl * rvL[i]) * m + dL[i] * (1.0f - m);
        float r = (R[i] + rl * rvR[i]) * m + dR[i] * (1.0f - m);
        l *= og; r *= og;
        if (! std::isfinite (l)) l = 0;
        if (! std::isfinite (r)) r = 0;
        L[i] = l; R[i] = r;
        outPk = juce::jmax (outPk, std::abs (l), std::abs (r));
    }

    // ---- write out
    if (numOut == 1)
    {
        buffer.copyFrom (0, 0, work, 0, n, 0.5f);
        buffer.addFrom (0, 0, work, 1, 0, n, 0.5f);
    }
    else
    {
        for (int c = 0; c < juce::jmin (numOut, 2); ++c) buffer.copyFrom (c, 0, work, c, 0, n);
    }
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    auto fall = [] (std::atomic<float>& a, float v) { a.store (juce::jmax (v, a.load() * 0.92f)); };
    fall (inLevel, inPk); fall (outLevel, outPk);
    compGrDb.store (maxGr); deessGrDb.store (maxDe);
}

// ---------------------------------------------------------------- presets & state
void VoxBloomProcessor::applyFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, numFactoryPresets)) return;
    const auto& fp = factoryPresets[index];
    const float vals[16] = { fp.bass, (float) fp.bassMode, fp.treble, (float) fp.trebleMode, fp.compress, (float) fp.compMode,
                             fp.deess, fp.doubler, (float) fp.dblMode, fp.reverb, (float) fp.reverbType, fp.delay,
                             (float) fp.delayType, fp.input, fp.mix, fp.output };
    for (int i = 0; i < 16; ++i)
        if (auto* prm = apvts.getParameter (paramOrder[i]))
            prm->setValueNotifyingHost (prm->convertTo0to1 (vals[i]));
    currentProgram = index;
    currentPresetName = fp.name;
}

void VoxBloomProcessor::setCurrentProgram (int index) { applyFactoryPreset (index); }

const juce::String VoxBloomProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, numFactoryPresets) ? juce::String (factoryPresets[index].name) : juce::String();
}

juce::ValueTree VoxBloomProcessor::captureState()
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    return s;
}

void VoxBloomProcessor::restoreState (const juce::ValueTree& s)
{
    if (! s.isValid() || ! s.hasType (apvts.state.getType())) return;
    // set through parameters so hosts get notified
    for (auto* id : paramOrder)
    {
        auto child = s.getChildWithProperty ("id", id);
        if (child.isValid())
            if (auto* prm = apvts.getParameter (id))
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) child.getProperty ("value")));
    }
    currentPresetName = s.getProperty ("presetName", currentPresetName).toString();
}

void VoxBloomProcessor::switchAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abSlot) return;
    abStore[abSlot] = captureState();
    abSlot = slot;
    restoreState (abStore[abSlot]);
}

void VoxBloomProcessor::copyCurrentToOtherSlot()
{
    abStore[1 - abSlot] = captureState();
}

juce::File VoxBloomProcessor::getUserPresetFolder()
{
#if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Hotwheelz Audio/VoxBloom");
#else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Hotwheelz Audio/VoxBloom/Presets");
#endif
}

juce::Array<juce::File> VoxBloomProcessor::getUserPresets() const
{
    auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.vbpreset");
    files.sort();
    return files;
}

bool VoxBloomProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto dir = getUserPresetFolder();
    if (! dir.createDirectory()) return false;
    currentPresetName = name;
    auto xml = captureState().createXml();
    return xml != nullptr && xml->writeTo (dir.getChildFile (name + ".vbpreset"));
}

bool VoxBloomProcessor::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr) return false;
    restoreState (juce::ValueTree::fromXml (*xml));
    currentPresetName = file.getFileNameWithoutExtension();
    return true;
}

void VoxBloomProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto s = captureState();
    s.setProperty ("editorW", editorWidth, nullptr);
    s.setProperty ("editorH", editorHeight, nullptr);
    s.setProperty ("program", currentProgram, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void VoxBloomProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto s = juce::ValueTree::fromXml (*xml);
        if (s.hasType (apvts.state.getType()))
        {
            apvts.replaceState (s);
            currentPresetName = s.getProperty ("presetName", "Clean Slate").toString();
            editorWidth  = juce::jlimit (700, 2400, (int) s.getProperty ("editorW", 1000));
            editorHeight = juce::jlimit (420, 1440, (int) s.getProperty ("editorH", 600));
            currentProgram = juce::jlimit (0, numFactoryPresets - 1, (int) s.getProperty ("program", 0));
        }
    }
}

juce::AudioProcessorEditor* VoxBloomProcessor::createEditor() { return new VoxBloomEditor (*this); }

#if ! VOXBLOOM_TEST_BUILD
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoxBloomProcessor(); }
#endif
