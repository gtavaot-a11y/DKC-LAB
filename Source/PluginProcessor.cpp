#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ids
{
    static const juce::String gate = "gate", sens = "sens", minLen = "minlen", release = "release",
                              hyst = "hyst", key = "key", scale = "scale", transpose = "transpose",
                              octave = "octave", dynVel = "dynvel", velocity = "velocity",
                              channel = "channel", bend = "bend", bendRange = "bendrange",
                              thru = "thru", low = "low", high = "high";
}

DKCLabProcessor::DKCLabProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DKCLAB", createLayout())
{
    for (auto& p : pitchHistory) p.store (-1.0f);
    for (auto& n : noteHistory)  n.store (-1);

    engine.onEvent = [this] (const dkc::VoiceToMidi::Event& e)
    {
        if (currentMidiOut == nullptr)
            return;

        const int offset = juce::jmax (0, e.sampleOffset);
        using T = dkc::VoiceToMidi::EventType;

        if (e.type == T::noteOn)
            currentMidiOut->addEvent (juce::MidiMessage::noteOn (midiChannel, e.note, (juce::uint8) e.value), offset);
        else if (e.type == T::noteOff)
            currentMidiOut->addEvent (juce::MidiMessage::noteOff (midiChannel, e.note), offset);
        else
            currentMidiOut->addEvent (juce::MidiMessage::pitchWheel (midiChannel, e.value), offset);

        if (capturing.load() && e.type != T::pitchBend)
        {
            int s1, n1, s2, n2;
            captureFifo.prepareToWrite (1, s1, n1, s2, n2);
            const CapturedEvent ce { e.note, e.value, e.type == T::noteOn, blockStartClock + offset };
            if (n1 > 0)      captureRing[(size_t) s1] = ce;
            else if (n2 > 0) captureRing[(size_t) s2] = ce;
            captureFifo.finishedWrite (n1 + n2);
        }
    };
}

juce::AudioProcessorValueTreeState::ParameterLayout DKCLabProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    auto pid = [] (const String& s) { return ParameterID { s, 1 }; };

    StringArray keys { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    StringArray scales;
    for (const char* const* n = dkc::getScaleNames(); *n != nullptr; ++n) scales.add (*n);

    l.add (std::make_unique<AudioParameterFloat> (pid (ids::gate), "Gate",
              NormalisableRange<float> (-80.0f, -10.0f, 0.1f), -48.0f,
              AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (pid (ids::sens), "Sensitivity",
              NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.45f));
    l.add (std::make_unique<AudioParameterFloat> (pid (ids::minLen), "Note Length",
              NormalisableRange<float> (10.0f, 300.0f, 1.0f, 0.6f), 55.0f,
              AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (pid (ids::release), "Release",
              NormalisableRange<float> (10.0f, 400.0f, 1.0f, 0.6f), 60.0f,
              AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (pid (ids::hyst), "Stability",
              NormalisableRange<float> (0.0f, 100.0f, 1.0f), 30.0f,
              AudioParameterFloatAttributes().withLabel ("ct")));
    l.add (std::make_unique<AudioParameterChoice> (pid (ids::key), "Key", keys, 0));
    l.add (std::make_unique<AudioParameterChoice> (pid (ids::scale), "Scale", scales, 0));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::transpose), "Transpose", -12, 12, 0));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::octave), "Octave", -3, 3, 0));
    l.add (std::make_unique<AudioParameterBool> (pid (ids::dynVel), "Dynamic Velocity", true));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::velocity), "Velocity", 1, 127, 100));
    StringArray chans; for (int i = 1; i <= 16; ++i) chans.add (String (i));
    l.add (std::make_unique<AudioParameterChoice> (pid (ids::channel), "MIDI Channel", chans, 0));
    l.add (std::make_unique<AudioParameterBool> (pid (ids::bend), "Pitch Bend", false));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::bendRange), "Bend Range", 1, 24, 2));
    l.add (std::make_unique<AudioParameterBool> (pid (ids::thru), "Voice Thru", false));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::low), "Lowest Note", 24, 72, 33));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::high), "Highest Note", 60, 108, 96));
    return l;
}

dkc::EngineSettings DKCLabProcessor::readSettings() const
{
    auto v = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    dkc::EngineSettings s;
    s.gateDb        = v (ids::gate);
    s.sensitivity   = v (ids::sens);
    s.minNoteMs     = v (ids::minLen);
    s.releaseMs     = v (ids::release);
    s.hysteresisCt  = v (ids::hyst);
    s.key           = (int) v (ids::key);
    s.scale         = (int) v (ids::scale);
    s.transpose     = (int) v (ids::transpose);
    s.octave        = (int) v (ids::octave);
    s.dynamicVel    = v (ids::dynVel) > 0.5f;
    s.fixedVelocity = (int) v (ids::velocity);
    s.pitchBend     = v (ids::bend) > 0.5f;
    s.bendRange     = (int) v (ids::bendRange);
    s.lowNote       = (int) v (ids::low);
    s.highNote      = juce::jmax (s.lowNote + 1, (int) v (ids::high));
    return s;
}

void DKCLabProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    monoBuffer.setSize (1, juce::jmax (1, samplesPerBlock));
    engine.prepare (sampleRate);
}

void DKCLabProcessor::releaseResources() {}

bool DKCLabProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void DKCLabProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();

    midi.clear();
    currentMidiOut = &midi;

    // channel change -> release held note on old channel
    const int ch = (int) apvts.getRawParameterValue (ids::channel)->load() + 1;
    if (ch != lastChannel)
    {
        engine.allNotesOff (0);
        lastChannel = ch;
    }
    midiChannel = ch;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                hostBpm.store (*bpm);

    if (monoBuffer.getNumSamples() < n)
        monoBuffer.setSize (1, n, false, false, true);

    auto* mono = monoBuffer.getWritePointer (0);
    if (numIn <= 0)
        juce::FloatVectorOperations::clear (mono, n);
    else
    {
        juce::FloatVectorOperations::copy (mono, buffer.getReadPointer (0), n);
        for (int c = 1; c < numIn; ++c)
            juce::FloatVectorOperations::add (mono, buffer.getReadPointer (c), n);
        if (numIn > 1)
            juce::FloatVectorOperations::multiply (mono, 1.0f / (float) numIn, n);
    }

    blockStartClock = captureClock.load();
    engine.process (mono, n, readSettings());
    if (capturing.load())
        captureClock.store (blockStartClock + n);

    currentMidiOut = nullptr;

    // display data
    dispRaw.store (engine.lastRaw);
    dispLevelDb.store (engine.lastLevelDb);
    dispConfidence.store (engine.lastConfidence);
    dispNote.store (engine.currentOut);
    const int w = historyWrite.load();
    pitchHistory[(size_t) w].store (engine.lastRaw);
    noteHistory[(size_t) w].store (engine.currentOut);
    historyWrite.store ((w + 1) % historySize);

    if (apvts.getRawParameterValue (ids::thru)->load() < 0.5f)
        buffer.clear();
    else
        for (int c = numIn; c < getTotalNumOutputChannels(); ++c)
            buffer.copyFrom (c, 0, buffer, 0, 0, n);
}

//==============================================================================
void DKCLabProcessor::startCapture()
{
    pullCapturedEvents();
    captured.clear();
    captureClock.store (0);
    capturing.store (true);
}

void DKCLabProcessor::stopCapture()
{
    capturing.store (false);
    pullCapturedEvents();
}

void DKCLabProcessor::clearCapture()
{
    const bool was = capturing.load();
    capturing.store (false);
    pullCapturedEvents();
    captured.clear();
    captureClock.store (0);
    capturing.store (was);
}

void DKCLabProcessor::pullCapturedEvents()
{
    int s1, n1, s2, n2;
    captureFifo.prepareToRead (captureFifo.getNumReady(), s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) captured.push_back (captureRing[(size_t) (s1 + i)]);
    for (int i = 0; i < n2; ++i) captured.push_back (captureRing[(size_t) (s2 + i)]);
    captureFifo.finishedRead (n1 + n2);
}

int DKCLabProcessor::getCapturedNoteCount() const
{
    int c = 0;
    for (auto& e : captured) if (e.on) ++c;
    return c;
}

juce::MidiFile DKCLabProcessor::buildMidiFile() const
{
    constexpr int ppq = 960;
    const double bpm = juce::jlimit (20.0, 400.0, hostBpm.load());
    const double ticksPerSample = (bpm / 60.0) * ppq / currentSampleRate;

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
    auto name = juce::MidiMessage::textMetaEvent (3, "DKC LAB Take");
    seq.addEvent (name, 0);

    int64_t first = -1, last = 0;
    for (auto& e : captured)
    {
        if (e.on && first < 0) first = e.sample;
        last = std::max (last, e.sample);
    }
    if (first < 0)
    {
        juce::MidiFile f; f.setTicksPerQuarterNote (ppq); f.addTrack (seq); return f;
    }

    std::array<int64_t, 128> openSince;
    openSince.fill (-1);
    std::array<int, 128> openVel {};

    auto toTick = [&] (int64_t s) { return std::round ((double) (s - first) * ticksPerSample); };

    for (auto& e : captured)
    {
        if (e.sample < first) continue;
        const int nn = juce::jlimit (0, 127, e.note);
        if (e.on)
        {
            if (openSince[(size_t) nn] >= 0)
                seq.addEvent (juce::MidiMessage::noteOff (1, nn), toTick (e.sample));
            openSince[(size_t) nn] = e.sample;
            openVel[(size_t) nn] = e.velocity;
            seq.addEvent (juce::MidiMessage::noteOn (1, nn, (juce::uint8) juce::jlimit (1, 127, e.velocity)), toTick (e.sample));
        }
        else if (openSince[(size_t) nn] >= 0)
        {
            seq.addEvent (juce::MidiMessage::noteOff (1, nn), toTick (e.sample));
            openSince[(size_t) nn] = -1;
        }
    }

    const int64_t end = std::max (last, captureClock.load());
    for (int nn = 0; nn < 128; ++nn)
        if (openSince[(size_t) nn] >= 0)
            seq.addEvent (juce::MidiMessage::noteOff (1, nn), toTick (end));

    seq.sort();
    seq.updateMatchedPairs();

    juce::MidiFile f;
    f.setTicksPerQuarterNote (ppq);
    f.addTrack (seq);
    return f;
}

//==============================================================================
juce::AudioProcessorEditor* DKCLabProcessor::createEditor() { return new DKCLabEditor (*this); }

void DKCLabProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DKCLabProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DKCLabProcessor(); }
