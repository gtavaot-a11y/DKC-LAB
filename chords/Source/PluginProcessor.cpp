#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ids
{
    static const juce::String gate = "gate", sens = "sens", minLen = "minlen", release = "release",
                              hold = "hold", poly = "poly", transpose = "transpose", velocity = "velocity",
                              dynVel = "dynvel", mode = "mode", complexity = "complexity",
                              chordOct = "chordoct", chordBass = "chordbass", channel = "channel",
                              thru = "thru", low = "low", high = "high";
}

DKCChordsProcessor::DKCChordsProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DKCCHORDS", createLayout())
{
    for (auto& c : dispChroma) c.store (0.0f);
    for (auto& p : progression) p.store (dkc::Chord().pack());

    engine.onEvent = [this] (const dkc::AudioToChords::Event& e)
    {
        if (currentMidiOut == nullptr)
            return;
        const int offset = juce::jmax (0, e.sampleOffset);
        const int ch = e.chordVoice ? chordChannel : noteChannel;
        const bool on = e.type == dkc::AudioToChords::EventType::noteOn;

        if (on) currentMidiOut->addEvent (juce::MidiMessage::noteOn (ch, e.note, (juce::uint8) juce::jlimit (1, 127, e.velocity)), offset);
        else    currentMidiOut->addEvent (juce::MidiMessage::noteOff (ch, e.note), offset);

        if (capturing.load())
            pushCapture ({ on ? 0 : 1, e.note, e.velocity, ch,
                          blockStartClock + offset - (e.chordVoice ? chordDelay : noteDelay) });
    };

    engine.onChord = [this] (const dkc::Chord& c, int offset)
    {
        const int n = progressionCount.load();
        progression[(size_t) (n % progressionSize)].store (c.pack());
        progressionCount.store (n + 1);
        if (capturing.load())
            pushCapture ({ 2, c.pack(), 0, 0, blockStartClock + juce::jmax (0, offset) - chordDelay });
    };
}

juce::AudioProcessorValueTreeState::ParameterLayout DKCChordsProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pid = [] (const String& s) { return ParameterID { s, 1 }; };

    l.add (std::make_unique<AudioParameterFloat> (pid (ids::gate), "Gate",
              NormalisableRange<float> (-80.0f, -10.0f, 0.1f), -50.0f,
              AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (pid (ids::sens), "Sensitivity",
              NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (pid (ids::minLen), "Note Length",
              NormalisableRange<float> (10.0f, 300.0f, 1.0f, 0.6f), 60.0f,
              AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (pid (ids::release), "Release",
              NormalisableRange<float> (10.0f, 500.0f, 1.0f, 0.6f), 80.0f,
              AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (pid (ids::hold), "Chord Hold",
              NormalisableRange<float> (20.0f, 1000.0f, 1.0f, 0.5f), 150.0f,
              AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::poly), "Max Notes", 1, 8, 6));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::transpose), "Transpose", -24, 24, 0));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::velocity), "Velocity", 1, 127, 100));
    l.add (std::make_unique<AudioParameterBool> (pid (ids::dynVel), "Dynamic Velocity", true));
    l.add (std::make_unique<AudioParameterChoice> (pid (ids::mode), "MIDI Output",
              StringArray { "Notes", "Chords", "Notes + Chords" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (pid (ids::complexity), "Chord Types",
              StringArray { "Triads", "7ths", "Extended" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (pid (ids::chordOct), "Chord Octave",
              StringArray { "C1", "C2", "C3", "C4", "C5" }, 2));
    l.add (std::make_unique<AudioParameterBool> (pid (ids::chordBass), "Chord Bass", true));
    StringArray chans; for (int i = 1; i <= 16; ++i) chans.add (String (i));
    l.add (std::make_unique<AudioParameterChoice> (pid (ids::channel), "MIDI Channel", chans, 0));
    l.add (std::make_unique<AudioParameterBool> (pid (ids::thru), "Audio Thru", true));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::low), "Lowest Note", 24, 72, 36));
    l.add (std::make_unique<AudioParameterInt> (pid (ids::high), "Highest Note", 60, 108, 96));
    return l;
}

dkc::ChordSettings DKCChordsProcessor::readSettings() const
{
    auto v = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    dkc::ChordSettings s;
    s.gateDb        = v (ids::gate);
    s.sensitivity   = v (ids::sens);
    s.minNoteMs     = v (ids::minLen);
    s.releaseMs     = v (ids::release);
    s.chordHoldMs   = v (ids::hold);
    s.maxPoly       = (int) v (ids::poly);
    s.transpose     = (int) v (ids::transpose);
    s.fixedVelocity = (int) v (ids::velocity);
    s.dynamicVel    = v (ids::dynVel) > 0.5f;
    s.mode          = (int) v (ids::mode);
    s.complexity    = (int) v (ids::complexity);
    s.chordOctave   = (int) v (ids::chordOct) + 1;
    s.chordBass     = v (ids::chordBass) > 0.5f;
    s.lowNote       = (int) v (ids::low);
    s.highNote      = juce::jmax (s.lowNote + 1, (int) v (ids::high));
    return s;
}

void DKCChordsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    monoBuffer.setSize (1, juce::jmax (1, samplesPerBlock));
    engine.prepare (sampleRate);
    lastRouting = -1;
}

bool DKCChordsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void DKCChordsProcessor::pushCapture (const CapturedEvent& ce)
{
    int s1, n1, s2, n2;
    captureFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0)      captureRing[(size_t) s1] = ce;
    else if (n2 > 0) captureRing[(size_t) s2] = ce;
    captureFifo.finishedWrite (n1 + n2);
}

void DKCChordsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();

    midi.clear();
    currentMidiOut = &midi;
    blockStartClock = captureClock.load();

    const auto s = readSettings();

    // Routing changes: release everything on the old channels first
    const int ch = (int) apvts.getRawParameterValue (ids::channel)->load() + 1;
    const int routing = s.mode | (ch << 2) | ((s.transpose + 24) << 7) | (s.chordOctave << 13) | ((int) s.chordBass << 17);
    if (routing != lastRouting)
    {
        if (lastRouting >= 0)
            engine.allNotesOff (0);
        lastRouting = routing;
        noteChannel  = ch;
        chordChannel = s.mode == 2 ? (ch % 16) + 1 : ch;
    }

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

    noteDelay  = engine.detectionDelaySamples (s);
    chordDelay = noteDelay + (int) (s.chordHoldMs * 0.001 * currentSampleRate);
    engine.process (mono, n, s);
    if (capturing.load())
        captureClock.store (blockStartClock + n);

    currentMidiOut = nullptr;

    // display data
    dispLevelDb.store (engine.lastLevelDb);
    dispChord.store (engine.currentChord.pack());
    dispKey.store (engine.currentKey);
    for (int i = 0; i < 12; ++i) dispChroma[(size_t) i].store (engine.chromaDisplay[(size_t) i]);

    uint64_t lo = 0, hi = 0;
    for (int m = 0; m < 128; ++m)
        if (engine.sounding[(size_t) m])
            (m < 64 ? lo : hi) |= (uint64_t) 1 << (m & 63);
    const int w = historyWrite.load();
    history[(size_t) w].lo.store (lo);
    history[(size_t) w].hi.store (hi);
    history[(size_t) w].chord.store (engine.currentChord.pack());
    historyWrite.store ((w + 1) % historySize);

    if (apvts.getRawParameterValue (ids::thru)->load() < 0.5f)
        buffer.clear();
    else
        for (int c = numIn; c < getTotalNumOutputChannels(); ++c)
            buffer.copyFrom (c, 0, buffer, 0, 0, n);
}

//==============================================================================
void DKCChordsProcessor::startCapture()
{
    pullCapturedEvents();
    captured.clear();
    captureClock.store (0);
    capturing.store (true);
}

void DKCChordsProcessor::stopCapture()
{
    capturing.store (false);
    pullCapturedEvents();
}

void DKCChordsProcessor::clearCapture()
{
    const bool was = capturing.load();
    capturing.store (false);
    pullCapturedEvents();
    captured.clear();
    captureClock.store (0);
    capturing.store (was);
}

void DKCChordsProcessor::pullCapturedEvents()
{
    int s1, n1, s2, n2;
    captureFifo.prepareToRead (captureFifo.getNumReady(), s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) captured.push_back (captureRing[(size_t) (s1 + i)]);
    for (int i = 0; i < n2; ++i) captured.push_back (captureRing[(size_t) (s2 + i)]);
    captureFifo.finishedRead (n1 + n2);
}

int DKCChordsProcessor::getCapturedNoteCount() const
{
    int c = 0;
    for (auto& e : captured) if (e.kind == 0) ++c;
    return c;
}

juce::MidiFile DKCChordsProcessor::buildMidiFile() const
{
    constexpr int ppq = 960;
    const double bpm = juce::jlimit (20.0, 400.0, hostBpm.load());
    const double ticksPerSample = (bpm / 60.0) * ppq / currentSampleRate;

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "DKC CHORDS Take"), 0);

    // Captured times are already shifted back by the detection latency; the take starts at its first event.
    auto when = [] (const CapturedEvent& e) { return std::max<int64_t> (0, e.sample); };

    int64_t first = -1, last = 0;
    for (auto& e : captured)
    {
        if ((e.kind == 0 || e.kind == 2) && first < 0) first = when (e);
        last = std::max (last, when (e));
    }
    juce::MidiFile f;
    f.setTicksPerQuarterNote (ppq);
    if (first < 0) { f.addTrack (seq); return f; }

    auto toTick = [&] (int64_t s) { return std::round ((double) (std::max (s, first) - first) * ticksPerSample); };

    std::array<std::array<bool, 128>, 17> open {};
    for (auto& e : captured)
    {
        const double t = toTick (when (e));
        if (e.kind == 2)
        {
            const auto c = dkc::Chord::unpack (e.note);
            seq.addEvent (juce::MidiMessage::textMetaEvent (6, c.name()), t);   // marker = chord name
            continue;
        }
        const int nn = juce::jlimit (0, 127, e.note), ch = juce::jlimit (1, 16, e.channel);
        if (e.kind == 0)
        {
            if (open[(size_t) ch][(size_t) nn])
                seq.addEvent (juce::MidiMessage::noteOff (ch, nn), t);
            open[(size_t) ch][(size_t) nn] = true;
            seq.addEvent (juce::MidiMessage::noteOn (ch, nn, (juce::uint8) juce::jlimit (1, 127, e.velocity)), t);
        }
        else if (open[(size_t) ch][(size_t) nn])
        {
            seq.addEvent (juce::MidiMessage::noteOff (ch, nn), t);
            open[(size_t) ch][(size_t) nn] = false;
        }
    }

    const double end = toTick (std::max<int64_t> (last, captureClock.load() - noteDelay));
    for (int ch = 1; ch <= 16; ++ch)
        for (int nn = 0; nn < 128; ++nn)
            if (open[(size_t) ch][(size_t) nn])
                seq.addEvent (juce::MidiMessage::noteOff (ch, nn), end);

    seq.sort();
    seq.updateMatchedPairs();
    f.addTrack (seq);
    return f;
}

//==============================================================================
juce::AudioProcessorEditor* DKCChordsProcessor::createEditor() { return new DKCChordsEditor (*this); }

void DKCChordsProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DKCChordsProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DKCChordsProcessor(); }
