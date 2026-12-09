#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VoiceEngine.h"
#include <atomic>

class DKCLabProcessor : public juce::AudioProcessor
{
public:
    DKCLabProcessor();
    ~DKCLabProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DKC LAB"; }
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
    std::atomic<float> dispRaw { -1.0f }, dispLevelDb { -100.0f }, dispConfidence { 0.0f };
    std::atomic<int>   dispNote { -1 };
    static constexpr int historySize = 400;
    std::array<std::atomic<float>, historySize> pitchHistory;
    std::array<std::atomic<int>, historySize>   noteHistory;
    std::atomic<int> historyWrite { 0 };

    //==== Capture (take recording) ============================================
    struct CapturedEvent { int note; int velocity; bool on; int64_t sample; };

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
    dkc::VoiceToMidi engine;
    dkc::EngineSettings readSettings() const;

    juce::AudioBuffer<float> monoBuffer;
    juce::MidiBuffer* currentMidiOut = nullptr;
    int midiChannel = 1;

    std::atomic<bool> capturing { false };
    std::atomic<int64_t> captureClock { 0 };
    juce::AbstractFifo captureFifo { 4096 };
    std::vector<CapturedEvent> captureRing = std::vector<CapturedEvent> (4096);
    std::vector<CapturedEvent> captured;       // message thread only
    std::atomic<double> hostBpm { 120.0 };
    double currentSampleRate = 44100.0;
    int64_t blockStartClock = 0;

    bool wasBypassedOrNoNotes = false;
    int lastChannel = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DKCLabProcessor)
};
