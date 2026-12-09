#include "PluginEditor.h"

using namespace dkcui;

static juce::String noteName (int midi)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (midi < 0) return "--";
    return juce::String (names[midi % 12]) + juce::String (midi / 12 - 1);
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, panelHi);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::ToggleButton::textColourId, text);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);
    const float thick = 4.0f;

    juce::Path track;
    track.addCentredArc (c.x, c.y, r - thick, r - thick, 0.0f, start, end, true);
    g.setColour (line);
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // bipolar knobs fill from centre
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (start + end) * 0.5f : start;
    juce::Path val;
    val.addCentredArc (c.x, c.y, r - thick, r - thick, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (accent);
    g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float inner = r - thick * 2.8f;
    g.setGradientFill (juce::ColourGradient (panelHi.brighter (0.15f), c.x, c.y - inner,
                                             panel, c.x, c.y + inner, false));
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2, inner * 2);
    g.setColour (line);
    g.drawEllipse (c.x - inner, c.y - inner, inner * 2, inner * 2, 1.0f);

    juce::Path tick;
    tick.addRoundedRectangle (-1.5f, -inner + 3.0f, 3.0f, inner * 0.45f, 1.5f);
    g.setColour (text);
    g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? accent.withAlpha (0.16f) : panelHi);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? accent : (over ? dim : line));
    g.drawRoundedRectangle (r, 6.0f, 1.2f);

    auto dot = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.34f);
    g.setColour (on ? accent : dim.withAlpha (0.5f));
    g.fillEllipse (dot);

    g.setColour (on ? text : dim);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText (b.getButtonText().toUpperCase(), r.withTrimmedRight (6.0f), juce::Justification::centredLeft);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    auto base = b.getProperties().contains ("rec") ? accent2 : accent;
    g.setColour (on ? base : (down ? panelHi.brighter (0.2f) : over ? panelHi.brighter (0.1f) : panelHi));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? base : line);
    g.drawRoundedRectangle (r, 6.0f, 1.2f);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (panelHi);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (line);
    g.drawRoundedRectangle (r, 6.0f, 1.2f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (accent);
    g.fillPath (arrow);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::Font (12.5f));
    l->setColour (juce::Label::textColourId, dim);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

//==============================================================================
juce::File DragMidiPad::writeTempFile()
{
    proc.pullCapturedEvents();
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("DKC LAB");
    dir.createDirectory();
    auto stamp = juce::Time::getCurrentTime().formatted ("%H%M%S");
    auto file = dir.getChildFile ("DKC LAB Take " + stamp + ".mid");
    auto mf = proc.buildMidiFile();
    juce::FileOutputStream out (file);
    if (out.openedOk())
    {
        out.setPosition (0);
        out.truncate();
        mf.writeTo (out);
    }
    return file;
}

void DragMidiPad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const int notes = proc.getCapturedNoteCount();
    const bool has = notes > 0;
    g.setColour (has ? accent.withAlpha (0.12f) : panelHi);
    g.fillRoundedRectangle (r, 6.0f);

    juce::Path border;
    border.addRoundedRectangle (r, 6.0f);
    juce::Path dashed;
    const float dashes[] = { 5.0f, 4.0f };
    juce::PathStrokeType (1.3f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (has ? accent : line.brighter (0.3f));
    g.fillPath (dashed);

    g.setColour (has ? text : dim);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText (has ? juce::String::fromUTF8 ("\xe2\x87\xb2  DRAG MIDI  \xc2\xb7  ") + juce::String (notes) + " notes"
                    : juce::String ("DRAG MIDI  (record a take first)"),
                getLocalBounds(), juce::Justification::centred);
}

void DragMidiPad::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6 || proc.getCapturedNoteCount() == 0)
        return;
    dragging = true;
    auto f = writeTempFile();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this,
                                                                   [this] { dragging = false; });
}

//==============================================================================
DKCLabEditor::DKCLabEditor (DKCLabProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    const char* knobIds[]    = { "gate", "sens", "minlen", "release", "hyst", "transpose", "octave", "velocity" };
    const char* knobLabels[] = { "GATE", "SENSITIVITY", "NOTE LEN", "RELEASE", "STABILITY", "TRANSPOSE", "OCTAVE", "VELOCITY" };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
        k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        addAndMakeVisible (k.slider);
        k.label.setText (knobLabels[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (juce::Font (11.5f, juce::Font::bold));
        k.label.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (k.label);
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, knobIds[i], k.slider);
    }
    knobs[1].slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; };
    knobs[1].slider.updateText();

    auto setupBox = [this] (juce::ComboBox& box, juce::Label& lab, const juce::String& title, const juce::String& paramId)
    {
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
            box.addItemList (param->choices, 1);
        addAndMakeVisible (box);
        lab.setText (title, juce::dontSendNotification);
        lab.setFont (juce::Font (11.5f, juce::Font::bold));
        lab.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (lab);
    };
    setupBox (keyBox, keyLabel, "KEY", "key");
    setupBox (scaleBox, scaleLabel, "SCALE", "scale");
    setupBox (channelBox, channelLabel, "MIDI CH", "channel");
    keyAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", keyBox);
    scaleAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);
    channelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "channel", channelBox);

    for (auto* b : { &dynVelBtn, &bendBtn, &thruBtn })
        addAndMakeVisible (b);
    dynVelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "dynvel", dynVelBtn);
    bendAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bend", bendBtn);
    thruAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "thru", thruBtn);

    recBtn.getProperties().set ("rec", true);
    recBtn.setClickingTogglesState (false);
    recBtn.onClick = [this]
    {
        if (proc.isCapturing()) proc.stopCapture(); else proc.startCapture();
        recBtn.setToggleState (proc.isCapturing(), juce::dontSendNotification);
        recBtn.setButtonText (proc.isCapturing() ? juce::String::fromUTF8 ("\xe2\x96\xa0 STOP") : juce::String::fromUTF8 ("\xe2\x97\x8f REC"));
        dragPad.repaint();
    };
    recBtn.setButtonText (juce::String::fromUTF8 ("\xe2\x97\x8f REC"));
    clearBtn.onClick = [this] { proc.clearCapture(); dragPad.repaint(); };
    saveBtn.onClick = [this]
    {
        proc.pullCapturedEvents();
        chooser = std::make_unique<juce::FileChooser> ("Save MIDI take",
                     juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("DKC LAB Take.mid"),
                     "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File()) return;
                f = f.withFileExtension ("mid");
                f.deleteFile();
                juce::FileOutputStream out (f);
                if (out.openedOk())
                    proc.buildMidiFile().writeTo (out);
            });
    };
    for (auto* b : { &recBtn, &clearBtn, &saveBtn })
        addAndMakeVisible (b);
    addAndMakeVisible (dragPad);

    setSize (900, 540);
    startTimerHz (40);
}

DKCLabEditor::~DKCLabEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DKCLabEditor::timerCallback()
{
    if (proc.isCapturing())
    {
        proc.pullCapturedEvents();
        dragPad.repaint();
    }
    const float lvl = proc.dispLevelDb.load();
    smoothLevel = lvl > smoothLevel ? lvl : smoothLevel - 1.5f;
    repaint (noteCardArea.toNearestInt().expanded (2));
    repaint (traceArea.toNearestInt().expanded (2));
    repaint (0, 0, getWidth(), 64);
}

void DKCLabEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    // header
    auto header = getLocalBounds().removeFromTop (64).toFloat();
    g.setGradientFill (juce::ColourGradient (panel, 0, 0, bg, 0, 64, false));
    g.fillRect (header);
    g.setColour (line);
    g.drawHorizontalLine (63, 0, (float) getWidth());

    // logo mark: stylised waveform -> midi blocks
    {
        auto m = juce::Rectangle<float> (20, 16, 32, 32);
        g.setColour (accent);
        g.fillRoundedRectangle (m, 7.0f);
        g.setColour (bg);
        const float hs[] = { 8, 16, 11, 20, 13 };
        for (int i = 0; i < 5; ++i)
            g.fillRoundedRectangle (m.getX() + 5 + i * 4.6f, m.getCentreY() - hs[i] * 0.5f, 2.6f, hs[i], 1.3f);
    }
    g.setColour (text);
    g.setFont (juce::Font (28.0f, juce::Font::bold));
    g.drawText ("DKC", 62, 12, 70, 40, juce::Justification::centredLeft);
    g.setColour (accent);
    g.drawText ("LAB", 124, 12, 70, 40, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 ("VOICE \xe2\x86\x92 MIDI   \xc2\xb7   v1.0"), 190, 12, 220, 40, juce::Justification::centredLeft);

    // status pill
    {
        auto pill = juce::Rectangle<float> ((float) getWidth() - 250, 18, 230, 28);
        g.setColour (panelHi);
        g.fillRoundedRectangle (pill, 14.0f);
        const bool rec = proc.isCapturing();
        g.setColour (rec ? accent2 : (proc.dispNote.load() >= 0 ? accent : dim.withAlpha (0.5f)));
        g.fillEllipse (pill.getX() + 12, pill.getCentreY() - 4, 8, 8);
        g.setColour (text);
        g.setFont (juce::Font (12.5f, juce::Font::bold));
        juce::String s = rec ? "RECORDING TAKE" : (proc.dispNote.load() >= 0 ? "SENDING MIDI" : "LISTENING");
        s << "   " << juce::String (proc.getHostBpm(), 1) << " BPM";
        g.drawText (s, pill.withTrimmedLeft (28), juce::Justification::centredLeft);
    }

    // panels
    auto drawPanel = [&] (juce::Rectangle<float> r)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (line);
        g.drawRoundedRectangle (r, 10.0f, 1.0f);
    };
    drawPanel (noteCardArea);
    drawPanel (traceArea);
    drawPanel ({ 16, 322, (float) getWidth() - 32, 140 });
    drawPanel ({ 16, 472, (float) getWidth() - 32, 54 });

    drawNoteCard (g, noteCardArea);
    drawTrace (g, traceArea);
}

void DKCLabEditor::drawNoteCard (juce::Graphics& g, juce::Rectangle<float> r)
{
    r = r.reduced (16);
    const int note = proc.dispNote.load();
    const float raw = proc.dispRaw.load();

    g.setColour (dim);
    g.setFont (juce::Font (11.5f, juce::Font::bold));
    g.drawText ("MIDI OUT", r.removeFromTop (16), juce::Justification::centredLeft);

    g.setColour (note >= 0 ? accent : dim.withAlpha (0.4f));
    g.setFont (juce::Font (64.0f, juce::Font::bold));
    g.drawText (noteName (note), r.removeFromTop (78), juce::Justification::centred);

    g.setColour (dim);
    g.setFont (juce::Font (13.0f));
    juce::String info = raw > 0 ? juce::String (440.0 * std::pow (2.0, (raw - 69.0) / 12.0), 1) + " Hz   " + noteName (juce::roundToInt (raw)) + " in"
                                : juce::String ("no pitch");
    g.drawText (info, r.removeFromTop (20), juce::Justification::centred);
    r.removeFromTop (10);

    // tuner: cents off nearest semitone
    auto tuner = r.removeFromTop (26);
    g.setColour (panelHi);
    g.fillRoundedRectangle (tuner, 5.0f);
    g.setColour (line.brighter (0.3f));
    g.fillRect (tuner.getCentreX() - 0.5f, tuner.getY() + 3, 1.0f, tuner.getHeight() - 6);
    if (raw > 0)
    {
        const float cents = (raw - std::round (raw)) * 100.0f;
        const float x = tuner.getCentreX() + cents / 50.0f * (tuner.getWidth() * 0.5f - 8);
        g.setColour (std::abs (cents) < 15 ? accent : warn);
        g.fillRoundedRectangle (x - 4, tuner.getY() + 4, 8, tuner.getHeight() - 8, 3.0f);
        g.setFont (juce::Font (11.0f));
        g.setColour (dim);
        g.drawText ((cents >= 0 ? "+" : "") + juce::String (juce::roundToInt (cents)) + " ct",
                    r.removeFromTop (18), juce::Justification::centred);
    }
    else
        r.removeFromTop (18);

    r.removeFromTop (6);
    // input level
    auto lvl = r.removeFromTop (12);
    g.setColour (dim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ("IN", lvl.removeFromLeft (22), juce::Justification::centredLeft);
    g.setColour (panelHi);
    g.fillRoundedRectangle (lvl, 4.0f);
    const float norm = juce::jlimit (0.0f, 1.0f, (smoothLevel + 80.0f) / 80.0f);
    const float gate = juce::jlimit (0.0f, 1.0f, (proc.apvts.getRawParameterValue ("gate")->load() + 80.0f) / 80.0f);
    g.setColour (smoothLevel > proc.apvts.getRawParameterValue ("gate")->load() ? accent : dim);
    g.fillRoundedRectangle (lvl.withWidth (lvl.getWidth() * norm), 4.0f);
    g.setColour (warn);
    g.fillRect (lvl.getX() + lvl.getWidth() * gate - 1, lvl.getY() - 2, 2.0f, lvl.getHeight() + 4);
}

void DKCLabEditor::drawTrace (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto area = r.reduced (14);
    g.setColour (dim);
    g.setFont (juce::Font (11.5f, juce::Font::bold));
    g.drawText ("PITCH  /  NOTES", area.removeFromTop (16), juce::Justification::centredLeft);
    area.removeFromTop (6);

    const int N = DKCLabProcessor::historySize;
    const int w = proc.historyWrite.load();

    // auto range around recent pitches
    float lo = 1000, hi = -1000;
    for (int i = 0; i < N; ++i)
    {
        const float p = proc.pitchHistory[(size_t) i].load();
        if (p > 0) { lo = juce::jmin (lo, p); hi = juce::jmax (hi, p); }
    }
    if (lo > hi) { lo = 52; hi = 76; }
    float centre = (lo + hi) * 0.5f;
    float span = juce::jmax (24.0f, hi - lo + 6.0f);
    lo = std::floor (centre - span * 0.5f); hi = lo + std::ceil (span);

    auto yFor = [&] (float m) { return area.getBottom() - (m - lo) / (hi - lo) * area.getHeight(); };
    const float rowH = area.getHeight() / (hi - lo);

    // piano-roll rows
    for (int m = (int) lo; m < (int) hi; ++m)
    {
        const int pc = ((m % 12) + 12) % 12;
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        g.setColour (black ? bg.withAlpha (0.55f) : panelHi.withAlpha (0.35f));
        g.fillRect (area.getX(), yFor ((float) m + 1), area.getWidth(), rowH);
        if (pc == 0)
        {
            g.setColour (line.brighter (0.2f));
            g.drawHorizontalLine ((int) yFor ((float) m), area.getX(), area.getRight());
            g.setColour (dim);
            g.setFont (juce::Font (10.0f));
            g.drawText (noteName (m), (int) area.getX() + 4, (int) yFor ((float) m) - 13, 40, 12, juce::Justification::left);
        }
    }

    const float dx = area.getWidth() / (float) (N - 1);

    // note blocks
    int runStart = -1, runNote = -1;
    auto flush = [&] (int endIdx)
    {
        if (runNote < 0 || runStart < 0) return;
        const float x0 = area.getX() + runStart * dx, x1 = area.getX() + endIdx * dx;
        const float oct = (float) (proc.apvts.getRawParameterValue ("octave")->load() * 12
                                 + proc.apvts.getRawParameterValue ("transpose")->load());
        const float y = yFor ((float) runNote - oct + 1);
        auto box = juce::Rectangle<float> (x0, y, juce::jmax (2.0f, x1 - x0), rowH).reduced (0, 0.5f);
        g.setColour (accent.withAlpha (0.28f));
        g.fillRoundedRectangle (box, 2.0f);
        g.setColour (accent);
        g.drawRoundedRectangle (box, 2.0f, 1.0f);
    };
    for (int i = 0; i < N; ++i)
    {
        const int n = proc.noteHistory[(size_t) ((w + i) % N)].load();
        if (n != runNote) { flush (i); runStart = i; runNote = n; }
    }
    flush (N - 1);

    // pitch line
    juce::Path path;
    bool penDown = false;
    for (int i = 0; i < N; ++i)
    {
        const float p = proc.pitchHistory[(size_t) ((w + i) % N)].load();
        if (p <= 0) { penDown = false; continue; }
        const float x = area.getX() + i * dx, y = yFor (p + 0.5f);
        if (! penDown) { path.startNewSubPath (x, y); penDown = true; }
        else path.lineTo (x, y);
    }
    g.setColour (accent2);
    g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // legend
    g.setFont (juce::Font (10.5f));
    g.setColour (accent2);
    g.drawText ("voice", (int) area.getRight() - 110, (int) area.getY() - 20, 50, 14, juce::Justification::right);
    g.setColour (accent);
    g.drawText ("midi", (int) area.getRight() - 54, (int) area.getY() - 20, 50, 14, juce::Justification::right);
}

void DKCLabEditor::resized()
{
    noteCardArea = { 16, 76, 250, 234 };
    traceArea    = { 278, 76, (float) getWidth() - 294, 234 };

    // knobs row
    auto row = juce::Rectangle<int> (26, 332, getWidth() - 52, 120);
    auto combos = row.removeFromRight (150);
    const int kw = row.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto cell = row.removeFromLeft (kw);
        k.label.setBounds (cell.removeFromTop (16));
        k.slider.setBounds (cell.reduced (4, 0));
    }
    auto place = [] (juce::Rectangle<int>& area, juce::Label& l, juce::ComboBox& b)
    {
        auto r = area.removeFromTop (40);
        l.setBounds (r.removeFromLeft (58).withTrimmedTop (2));
        b.setBounds (r.reduced (0, 6));
    };
    place (combos, keyLabel, keyBox);
    place (combos, scaleLabel, scaleBox);
    place (combos, channelLabel, channelBox);

    // bottom bar
    auto bar = juce::Rectangle<int> (26, 482, getWidth() - 52, 34);
    dynVelBtn.setBounds (bar.removeFromLeft (128)); bar.removeFromLeft (8);
    bendBtn.setBounds (bar.removeFromLeft (118));   bar.removeFromLeft (8);
    thruBtn.setBounds (bar.removeFromLeft (118));   bar.removeFromLeft (18);
    saveBtn.setBounds (bar.removeFromRight (96));   bar.removeFromRight (8);
    clearBtn.setBounds (bar.removeFromRight (72));  bar.removeFromRight (8);
    recBtn.setBounds (bar.removeFromLeft (84));     bar.removeFromLeft (8);
    dragPad.setBounds (bar);
}
