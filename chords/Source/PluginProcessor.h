#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ChordEngine.h"
#include <atomic>

class DKCChordsProcessor : public juce::AudioProcessor
{
public:
    DKCChordsProcessor();
    ~DKCChordsProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DKC CHORDS"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    //==== Display data (audio thread -> UI) ===================================
    std::atomic<float> dispLevelDb { -100.0f };
    std::atomic<int>   dispChord { dkc::Chord().pack() }, dispKey { -1 };
    std::array<std::atomic<float>, 12> dispChroma;

    static constexpr int historySize = 320;
    struct HistoryColumn
    {
        std::atomic<uint64_t> lo { 0 }, hi { 0 };   // 128-bit set of sounding notes
        std::atomic<int> chord { dkc::Chord().pack() };
    };
    std::array<HistoryColumn, historySize> history;
    std::atomic<int> historyWrite { 0 };

    static constexpr int progressionSize = 16;
    std::array<std::atomic<int>, progressionSize> progression;   // last chords, packed
    std::atomic<int> progressionCount { 0 };

    //==== Capture (take recording) ============================================
    struct CapturedEvent
    {
        int kind;          // 0 = note on, 1 = note off, 2 = chord marker
        int note, velocity, channel;
        int64_t sample;
    };

    void startCapture();
    void stopCapture();
    void clearCapture();
    bool isCapturing() const { return capturing.load(); }
    /** Message thread: drains new events from the FIFO. */
    void pullCapturedEvents();
    int  getCapturedNoteCount() const;
    juce::MidiFile buildMidiFile() const;
    double getHostBpm() const { return hostBpm.load(); }

private:
    dkc::AudioToChords engine;
    dkc::ChordSettings readSettings() const;
    void pushCapture (const CapturedEvent&);

    juce::AudioBuffer<float> monoBuffer;
    juce::MidiBuffer* currentMidiOut = nullptr;
    int noteChannel = 1, chordChannel = 2;

    std::atomic<bool> capturing { false };
    std::atomic<int64_t> captureClock { 0 };
    int noteDelay = 0, chordDelay = 0;   // audio thread: detection latency to remove from captured events
    juce::AbstractFifo captureFifo { 8192 };
    std::vector<CapturedEvent> captureRing = std::vector<CapturedEvent> (8192);
    std::vector<CapturedEvent> captured;       // message thread only
    std::atomic<double> hostBpm { 120.0 };
    double currentSampleRate = 44100.0;
    int64_t blockStartClock = 0;

    int lastRouting = -1;   // detects mode / channel / voicing changes that need an all-notes-off

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DKCChordsProcessor)
};
