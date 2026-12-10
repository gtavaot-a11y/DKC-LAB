#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace dkcui
{
    const juce::Colour bg      { 0xff0b0d12 };
    const juce::Colour panel   { 0xff141821 };
    const juce::Colour panelHi { 0xff1c2230 };
    const juce::Colour line    { 0xff262d3d };
    const juce::Colour text    { 0xffe8ecf4 };
    const juce::Colour dim     { 0xff7c869c };
    const juce::Colour accent  { 0xff00e5a8 };
    const juce::Colour accent2 { 0xffff3d7f };
    const juce::Colour chordC  { 0xff8b7bff };
    const juce::Colour warn    { 0xffffc53d };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float start, float end, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (13.5f, juce::Font::bold)); }
        juce::Label* createSliderTextBox (juce::Slider&) override;
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (13.0f, juce::Font::bold)); }
    };
}

//==============================================================================
class DragMidiPad : public juce::Component
{
public:
    explicit DragMidiPad (DKCChordsProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    juce::File writeTempFile();

private:
    DKCChordsProcessor& proc;
    bool dragging = false;
};

//==============================================================================
class DKCChordsEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DKCChordsEditor (DKCChordsProcessor&);
    ~DKCChordsEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawChordCard (juce::Graphics&, juce::Rectangle<float>);
    void drawRoll (juce::Graphics&, juce::Rectangle<float>);
    void drawChroma (juce::Graphics&, juce::Rectangle<float>);
    void drawProgression (juce::Graphics&, juce::Rectangle<float>);
    dkc::Spelling spelling() const { return dkc::spellingForKey (proc.dispKey.load()); }

    DKCChordsProcessor& proc;
    dkcui::LookAndFeel lnf;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    std::array<Knob, 8> knobs;

    struct Combo
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    std::array<Combo, 4> combos;

    juce::ToggleButton dynVelBtn { "Dynamic Vel" }, bassBtn { "Chord Bass" }, thruBtn { "Audio Thru" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dynVelAtt, bassAtt, thruAtt;

    juce::TextButton recBtn { "REC" }, clearBtn { "CLEAR" }, saveBtn { "SAVE .MID" };
    DragMidiPad dragPad { proc };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<float> chordArea, rollArea, chromaArea, progArea, knobPanel, barPanel;
    float smoothLevel = -100.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DKCChordsEditor)
};
