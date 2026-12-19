// BeatBloom - audio processor implementation
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace vb;

static const juce::StringArray lowModes  { "50 Hz", "80 Hz", "120 Hz" };
static const juce::StringArray highModes { "Snap 4k", "Air 8k", "Sheen 12k" };
static const juce::StringArray compModes { "Glue", "Smash", "Pump" };
static const juce::StringArray satModes  { "Tape", "Tube", "Crunch" };
static const juce::StringArray roomTypes { "Room", "Plate", "Hall" };

static const char* paramOrder[] = { ParamID::low, ParamID::lowMode, ParamID::high, ParamID::highMode,
                                    ParamID::compress, ParamID::compMode, ParamID::transient, ParamID::saturate,
                                    ParamID::satMode, ParamID::width, ParamID::room, ParamID::roomType,
                                    ParamID::input, ParamID::mix, ParamID::output, ParamID::clip };
enum { P_LOW, P_LOWMODE, P_HIGH, P_HIGHMODE, P_COMP, P_COMPMODE, P_TRANS, P_SAT, P_SATMODE,
       P_WIDTH, P_ROOM, P_ROOMTYPE, P_IN, P_MIX, P_OUT, P_CLIP };

static constexpr float clipCeiling = 0.966f; // -0.3 dBFS

juce::AudioProcessorValueTreeState::ParameterLayout BeatBloomProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    auto dbAttr = AudioParameterFloatAttributes().withLabel ("dB")
        .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; });
    auto amtAttr = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return String (v, 1); });
    auto bipAttr = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1); });
    auto pctAttr = AudioParameterFloatAttributes().withLabel ("%")
        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + "%"; });

    auto f = [&] (const char* id, const char* name, float lo, float hi, float def, const AudioParameterFloatAttributes& a, float step = 0.01f)
    { ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def, a)); };
    auto c = [&] (const char* id, const char* name, const StringArray& items, int def)
    { ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    f (ParamID::low,       "Low",        -12.0f, 12.0f, 0.0f, dbAttr);
    c (ParamID::lowMode,   "Low Mode",   lowModes, 1);
    f (ParamID::high,      "High",       -12.0f, 12.0f, 0.0f, dbAttr);
    c (ParamID::highMode,  "High Mode",  highModes, 1);
    f (ParamID::compress,  "Compress",   0.0f, 10.0f, 0.0f, amtAttr);
    c (ParamID::compMode,  "Compress Mode", compModes, 0);
    f (ParamID::transient, "Transient", -10.0f, 10.0f, 0.0f, bipAttr);
    f (ParamID::saturate,  "Saturate",   0.0f, 10.0f, 0.0f, amtAttr);
    c (ParamID::satMode,   "Saturate Mode", satModes, 0);
    f (ParamID::width,     "Width",      0.0f, 200.0f, 100.0f, pctAttr, 0.1f);
    f (ParamID::room,      "Room",       0.0f, 10.0f, 0.0f, amtAttr);
    c (ParamID::roomType,  "Room Type",  roomTypes, 0);
    f (ParamID::input,     "Input",     -18.0f, 18.0f, 0.0f, dbAttr);
    f (ParamID::mix,       "Mix",        0.0f, 100.0f, 100.0f, pctAttr, 0.1f);
    f (ParamID::output,    "Output",    -18.0f, 12.0f, 0.0f, dbAttr);
    c (ParamID::clip, "Clip", StringArray { "Off", "On" }, 0); // choice (not bool) so hosts/validators round-trip it exactly

    return { ps.begin(), ps.end() };
}

BeatBloomProcessor::BeatBloomProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BeatBloom", createLayout())
{
    for (int i = 0; i < numParams; ++i)
        p[i] = apvts.getRawParameterValue (paramOrder[i]);
    abStore[0] = captureState();
    abStore[1] = captureState();
}

bool BeatBloomProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void BeatBloomProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    const int n = juce::jmax (samplesPerBlock, 32);
    work.setSize (2, n); revBuf.setSize (2, n); dryBuf.setSize (2, n);

    for (int c = 0; c < 2; ++c)
    {
        lowF[c].reset(); highF[c].reset(); roomHP[c].reset(); dcBlock[c].reset();
        roomHP[c].highPass (fs, 300.0);
        dcBlock[c].highPass (fs, 12.0);
    }
    scHP.reset(); scHP.highPass (fs, 90.0);
    sideHP1.reset(); sideHP1.highPass (fs, 140.0);
    sideHP2.reset(); sideHP2.highPass (fs, 140.0);
    comp.reset();
    trans.prepare (fs);
    reverbUnit.setSampleRate (fs); reverbUnit.reset();

    auto init = [&] (juce::SmoothedValue<float>& s, float v, double sec) { s.reset (fs, sec); s.setCurrentAndTargetValue (v); };
    init (inG, dbToGain (p[P_IN]->load()), 0.05);
    init (outG, dbToGain (p[P_OUT]->load()), 0.05);
    init (mixS, p[P_MIX]->load() * 0.01f, 0.05);
    init (roomLvl, 0, 0.05);
    init (widthS, p[P_WIDTH]->load() * 0.01f, 0.05);
    init (transS, p[P_TRANS]->load() * 0.1f, 0.03);
    init (satS, p[P_SAT]->load(), 0.05);
    init (lowDb, p[P_LOW]->load(), 0.04); init (highDb, p[P_HIGH]->load(), 0.04);

    lastLowDb = lastHighDb = 1000; lastLowMode = lastHighMode = lastCompMode = lastRoomType = -1; lastComp = -1;
    updateCoefficients (true);
}

void BeatBloomProcessor::updateCoefficients (bool force)
{
    static const double lowF0[]  = { 50.0, 80.0, 120.0 };
    static const double highF0[] = { 4000.0, 8000.0, 12000.0 };
    const int lm = (int) p[P_LOWMODE]->load(), hm = (int) p[P_HIGHMODE]->load();
    const float ld = lowDb.getCurrentValue(), hd = highDb.getCurrentValue();

    if (force || lm != lastLowMode || std::abs (ld - lastLowDb) > 1.0e-3f)
    {
        for (auto& b : lowF) b.lowShelf (fs, lowF0[lm], ld);
        lastLowMode = lm; lastLowDb = ld;
    }
    if (force || hm != lastHighMode || std::abs (hd - lastHighDb) > 1.0e-3f)
    {
        const double f0 = juce::jmin (highF0[hm], fs * 0.42);
        for (auto& b : highF) b.highShelf (fs, f0, hd);
        lastHighMode = hm; lastHighDb = hd;
    }

    const int cm = (int) p[P_COMPMODE]->load();
    const float ca = p[P_COMP]->load();
    if (force || cm != lastCompMode || ca != lastComp)
    {
        comp.configure (fs, ca * 0.1f, cm);
        lastCompMode = cm; lastComp = ca;
    }

    const int rt = (int) p[P_ROOMTYPE]->load();
    if (force || rt != lastRoomType)
    {
        static const float size[] = { 0.30f, 0.55f, 0.82f };
        static const float damp[] = { 0.60f, 0.25f, 0.45f };
        juce::Reverb::Parameters rp;
        rp.roomSize = size[rt]; rp.damping = damp[rt];
        rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = 1.0f; rp.freezeMode = 0.0f;
        reverbUnit.setParameters (rp);
        lastRoomType = rt;
    }
}

void BeatBloomProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    lowDb.setTargetValue (p[P_LOW]->load());
    highDb.setTargetValue (p[P_HIGH]->load());
    widthS.setTargetValue (p[P_WIDTH]->load() * 0.01f);
    transS.setTargetValue (p[P_TRANS]->load() * 0.1f);
    satS.setTargetValue (p[P_SAT]->load());
    roomLvl.setTargetValue (std::pow (p[P_ROOM]->load() * 0.1f, 1.5f) * 0.32f);

    lowDb.skip (n); highDb.skip (n);
    updateCoefficients (false);

    const int compMode = (int) p[P_COMPMODE]->load();
    const int satMode = (int) p[P_SATMODE]->load();
    const bool clipOn = p[P_CLIP]->load() > 0.5f;

    float inPk = 0, outPk = 0, maxGr = 0, maxClip = 0;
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
        l = highF[0].process (lowF[0].process (l));
        r = highF[1].process (lowF[1].process (r));

        // transient shaper (linked)
        const float tg = trans.computeGain (juce::jmax (std::abs (l), std::abs (r)), transS.getNextValue());
        l *= tg; r *= tg;

        // compressor (linked); Glue ignores the sub so the kick doesn't drive the whole bus
        float det = juce::jmax (std::abs (l), std::abs (r));
        const float subless = std::abs (scHP.process (0.5f * (l + r))) * 1.4f;
        if (compMode == 0) det = juce::jmax (subless, det * 0.35f);
        const float cg = comp.computeGain (det);
        l *= cg; r *= cg;
        maxGr = juce::jmin (maxGr, comp.lastGrDb);

        // saturation (blended in, so 0 is exactly clean)
        {
            const float amt = satS.getNextValue();
            if (amt > 0.0f)
            {
                const float drive = 1.0f + amt * 1.2f;
                const float norm = std::pow (drive, -0.75f);
                const float w = juce::jmin (1.0f, amt / 1.5f);
                const float sl = shape (l * drive, satMode) * norm - l;
                const float sr = shape (r * drive, satMode) * norm - r;
                l += w * dcBlock[0].process (sl); // DC-block the added harmonics (Tube is asymmetric)
                r += w * dcBlock[1].process (sr);
            }
        }

        // width (mid/side). Above 100% only the side signal above ~140 Hz is widened
        // (4th-order Linkwitz-Riley high-pass) while the low side fades to mono. 100% is exact.
        {
            const float w = widthS.getNextValue();
            const float mid = 0.5f * (l + r), side = 0.5f * (l - r);
            const float sHi = sideHP2.process (sideHP1.process (side));
            const float lowK = w <= 1.0f ? w : juce::jmax (0.0f, 2.0f - w);
            const float s2 = side * lowK + (w - lowK) * sHi;
            l = mid + s2; r = mid - s2;
        }

        rvL[i] = l; rvR[i] = r;
        L[i] = l; R[i] = r;
    }

    // room (block based send, high-passed so the kick stays dry)
    for (int i = 0; i < n; ++i) { rvL[i] = roomHP[0].process (rvL[i]); rvR[i] = roomHP[1].process (rvR[i]); }
    reverbUnit.processStereo (rvL, rvR, n);

    const float* dL = dryBuf.getReadPointer (0);
    const float* dR = dryBuf.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float rl = roomLvl.getNextValue();
        const float m = mixS.getNextValue(), og = outG.getNextValue();
        float l = ((L[i] + rl * rvL[i]) * m + dL[i] * (1.0f - m)) * og;
        float r = ((R[i] + rl * rvR[i]) * m + dR[i] * (1.0f - m)) * og;
        if (clipOn)
        {
            const float cl = softClip (l, clipCeiling), cr = softClip (r, clipCeiling);
            const float a = juce::jmax (std::abs (l), std::abs (r));
            if (a > 1.0e-6f) maxClip = juce::jmin (maxClip, gainToDb (juce::jmax (std::abs (cl), std::abs (cr)) / a));
            l = cl; r = cr;
        }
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
    compGrDb.store (maxGr); clipGrDb.store (maxClip);
}

// ---------------------------------------------------------------- presets & state
void BeatBloomProcessor::applyFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, numFactoryPresets)) return;
    const auto& fp = factoryPresets[index];
    const float vals[numParams] = { fp.low, (float) fp.lowMode, fp.high, (float) fp.highMode, fp.compress, (float) fp.compMode,
                                    fp.transient, fp.saturate, (float) fp.satMode, fp.width, fp.room, (float) fp.roomType,
                                    fp.input, fp.mix, fp.output, (float) fp.clip };
    for (int i = 0; i < numParams; ++i)
        if (auto* prm = apvts.getParameter (paramOrder[i]))
            prm->setValueNotifyingHost (prm->convertTo0to1 (vals[i]));
    currentProgram = index;
    currentPresetName = fp.name;
}

void BeatBloomProcessor::setCurrentProgram (int index) { applyFactoryPreset (index); }

const juce::String BeatBloomProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, numFactoryPresets) ? juce::String (factoryPresets[index].name) : juce::String();
}

juce::ValueTree BeatBloomProcessor::captureState()
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    return s;
}

void BeatBloomProcessor::restoreState (const juce::ValueTree& s)
{
    if (! s.isValid() || ! s.hasType (apvts.state.getType())) return;
    for (auto* id : paramOrder)
    {
        auto child = s.getChildWithProperty ("id", id);
        if (child.isValid())
            if (auto* prm = apvts.getParameter (id))
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) child.getProperty ("value")));
    }
    currentPresetName = s.getProperty ("presetName", currentPresetName).toString();
}

void BeatBloomProcessor::switchAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abSlot) return;
    abStore[abSlot] = captureState();
    abSlot = slot;
    restoreState (abStore[abSlot]);
}

void BeatBloomProcessor::copyCurrentToOtherSlot() { abStore[1 - abSlot] = captureState(); }

juce::File BeatBloomProcessor::getUserPresetFolder()
{
#if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Hotwheelz Audio/BeatBloom");
#else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Hotwheelz Audio/BeatBloom/Presets");
#endif
}

juce::Array<juce::File> BeatBloomProcessor::getUserPresets() const
{
    auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.bbpreset");
    files.sort();
    return files;
}

bool BeatBloomProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto dir = getUserPresetFolder();
    if (! dir.createDirectory()) return false;
    currentPresetName = name;
    auto xml = captureState().createXml();
    return xml != nullptr && xml->writeTo (dir.getChildFile (name + ".bbpreset"));
}

bool BeatBloomProcessor::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr) return false;
    restoreState (juce::ValueTree::fromXml (*xml));
    currentPresetName = file.getFileNameWithoutExtension();
    return true;
}

void BeatBloomProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto s = captureState();
    s.setProperty ("editorW", editorWidth, nullptr);
    s.setProperty ("editorH", editorHeight, nullptr);
    s.setProperty ("program", currentProgram, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void BeatBloomProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* BeatBloomProcessor::createEditor() { return new BeatBloomEditor (*this); }

#if ! BEATBLOOM_TEST_BUILD
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BeatBloomProcessor(); }
#endif
