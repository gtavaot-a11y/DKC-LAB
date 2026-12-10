#include "PluginEditor.h"

using namespace dkcui;

static juce::Font uiFont (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

static juce::String noteName (int midi)
{
    if (midi < 0) return "--";
    return juce::String (dkc::pitchClassName (midi % 12, dkc::Spelling::common)) + juce::String (midi / 12 - 1);
}

static bool chordContains (const dkc::Chord& c, int pc)
{
    if (c.isNone()) return false;
    const auto& q = dkc::chordQualities()[(size_t) c.quality];
    for (int t = 0; t < q.numTones; ++t)
        if ((c.root + q.tones[t]) % 12 == pc) return true;
    return false;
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
    g.setFont (uiFont (12.5f, true));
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
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (accent);
    g.fillPath (arrow);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (uiFont (12.5f));
    l->setColour (juce::Label::textColourId, dim);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

//==============================================================================
juce::File DragMidiPad::writeTempFile()
{
    proc.pullCapturedEvents();
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("DKC CHORDS");
    dir.createDirectory();
    auto stamp = juce::Time::getCurrentTime().formatted ("%H%M%S");
    auto file = dir.getChildFile ("DKC CHORDS Take " + stamp + ".mid");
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
    g.setFont (uiFont (12.5f, true));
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
DKCChordsEditor::DKCChordsEditor (DKCChordsProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    const char* knobIds[]    = { "gate", "sens", "minlen", "release", "hold", "poly", "transpose", "velocity" };
    const char* knobLabels[] = { "GATE", "SENSITIVITY", "NOTE LEN", "RELEASE", "CHORD HOLD", "MAX NOTES", "TRANSPOSE", "VELOCITY" };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
        k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        k.slider.setColour (juce::Slider::textBoxTextColourId, dim);
        k.slider.setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.3f));
        addAndMakeVisible (k.slider);
        k.label.setText (knobLabels[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (uiFont (11.0f, true));
        k.label.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (k.label);
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, knobIds[i], k.slider);
    }
    knobs[1].slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; };
    knobs[1].slider.updateText();

    const char* comboIds[]    = { "mode", "complexity", "chordoct", "channel" };
    const char* comboLabels[] = { "OUTPUT", "CHORDS", "CHORD OCT", "MIDI CH" };
    for (size_t i = 0; i < combos.size(); ++i)
    {
        auto& c = combos[i];
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (comboIds[i])))
            c.box.addItemList (param->choices, 1);
        addAndMakeVisible (c.box);
        c.label.setText (comboLabels[i], juce::dontSendNotification);
        c.label.setFont (uiFont (11.0f, true));
        c.label.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (c.label);
        c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, comboIds[i], c.box);
    }

    for (auto* b : { &dynVelBtn, &bassBtn, &thruBtn })
        addAndMakeVisible (b);
    dynVelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "dynvel", dynVelBtn);
    bassAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "chordbass", bassBtn);
    thruAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "thru", thruBtn);

    recBtn.getProperties().set ("rec", true);
    recBtn.setClickingTogglesState (false);
    auto updateRec = [this]
    {
        recBtn.setToggleState (proc.isCapturing(), juce::dontSendNotification);
        recBtn.setButtonText (proc.isCapturing() ? juce::String::fromUTF8 ("\xe2\x96\xa0 STOP") : juce::String::fromUTF8 ("\xe2\x97\x8f REC"));
    };
    recBtn.onClick = [this, updateRec]
    {
        if (proc.isCapturing()) proc.stopCapture(); else proc.startCapture();
        updateRec();
        dragPad.repaint();
    };
    updateRec();
    clearBtn.onClick = [this] { proc.clearCapture(); dragPad.repaint(); };
    saveBtn.onClick = [this]
    {
        proc.pullCapturedEvents();
        chooser = std::make_unique<juce::FileChooser> ("Save MIDI take",
                     juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("DKC CHORDS Take.mid"),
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

    setSize (960, 616);
    startTimerHz (30);
}

DKCChordsEditor::~DKCChordsEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DKCChordsEditor::timerCallback()
{
    if (proc.isCapturing())
    {
        proc.pullCapturedEvents();
        dragPad.repaint();
    }
    const float lvl = proc.dispLevelDb.load();
    smoothLevel = lvl > smoothLevel ? lvl : smoothLevel - 1.5f;
    for (auto r : { chordArea, rollArea, chromaArea, progArea })
        repaint (r.toNearestInt().expanded (2));
    repaint (0, 0, getWidth(), 64);
}

void DKCChordsEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    // header
    auto header = getLocalBounds().removeFromTop (64).toFloat();
    g.setGradientFill (juce::ColourGradient (panel, 0, 0, bg, 0, 64, false));
    g.fillRect (header);
    g.setColour (line);
    g.drawHorizontalLine (63, 0, (float) getWidth());

    // logo mark: stacked chord blocks
    {
        auto m = juce::Rectangle<float> (20, 16, 32, 32);
        g.setColour (accent);
        g.fillRoundedRectangle (m, 7.0f);
        g.setColour (bg);
        const float ys[] = { 8, 14, 20 };
        const float xs[] = { 6, 10, 6 };
        for (int i = 0; i < 3; ++i)
            g.fillRoundedRectangle (m.getX() + xs[i], m.getY() + ys[i], 16.0f, 3.4f, 1.6f);
    }
    g.setColour (text);
    g.setFont (uiFont (28.0f, true));
    g.drawText ("DKC", 62, 12, 70, 40, juce::Justification::centredLeft);
    g.setColour (accent);
    g.drawText ("CHORDS", 124, 12, 140, 40, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (uiFont (12.0f, true));
    g.drawText (juce::String::fromUTF8 ("AUDIO \xe2\x86\x92 MIDI + CHORDS   \xc2\xb7   v1.0"), 268, 12, 280, 40, juce::Justification::centredLeft);

    // status pill
    {
        auto pill = juce::Rectangle<float> ((float) getWidth() - 250, 18, 230, 28);
        g.setColour (panelHi);
        g.fillRoundedRectangle (pill, 14.0f);
        const bool rec = proc.isCapturing();
        const bool active = ! dkc::Chord::unpack (proc.dispChord.load()).isNone();
        g.setColour (rec ? accent2 : (active ? accent : dim.withAlpha (0.5f)));
        g.fillEllipse (pill.getX() + 12, pill.getCentreY() - 4, 8, 8);
        g.setColour (text);
        g.setFont (uiFont (12.5f, true));
        juce::String s = rec ? "RECORDING TAKE" : (active ? "SENDING MIDI" : "LISTENING");
        s << "   " << juce::String (proc.getHostBpm(), 1) << " BPM";
        g.drawText (s, pill.withTrimmedLeft (28), juce::Justification::centredLeft);
    }

    auto drawPanel = [&] (juce::Rectangle<float> r)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (line);
        g.drawRoundedRectangle (r, 10.0f, 1.0f);
    };
    for (auto r : { chordArea, rollArea, chromaArea, progArea, knobPanel, barPanel })
        drawPanel (r);

    drawChordCard (g, chordArea);
    drawRoll (g, rollArea);
    drawChroma (g, chromaArea);
    drawProgression (g, progArea);
}

void DKCChordsEditor::drawChordCard (juce::Graphics& g, juce::Rectangle<float> r)
{
    r = r.reduced (16);
    const auto chord = dkc::Chord::unpack (proc.dispChord.load());
    const auto sp = spelling();

    g.setColour (dim);
    g.setFont (uiFont (11.5f, true));
    g.drawText ("CHORD", r.removeFromTop (16), juce::Justification::centredLeft);

    g.setColour (chord.isNone() ? dim.withAlpha (0.4f) : accent);
    g.setFont (uiFont (60.0f, true));
    g.drawFittedText (chord.name (sp), r.removeFromTop (78).toNearestInt(), juce::Justification::centred, 1, 0.5f);

    // chord tones
    juce::String tones;
    if (! chord.isNone())
    {
        const auto& q = dkc::chordQualities()[(size_t) chord.quality];
        for (int t = 0; t < q.numTones; ++t)
            tones << dkc::pitchClassName (chord.root + q.tones[t], sp) << (t + 1 < q.numTones ? juce::String::fromUTF8 ("  \xc2\xb7  ") : "");
        if (chord.bass >= 0)
            tones << "   bass " << dkc::pitchClassName (chord.bass, sp);
    }
    else
        tones = "play or drop in some audio";
    g.setColour (text.withAlpha (0.85f));
    g.setFont (uiFont (14.0f));
    g.drawText (tones, r.removeFromTop (22), juce::Justification::centred);
    r.removeFromTop (14);

    // key
    auto keyRow = r.removeFromTop (30);
    g.setColour (panelHi);
    g.fillRoundedRectangle (keyRow, 6.0f);
    g.setColour (dim);
    g.setFont (uiFont (11.5f, true));
    g.drawText ("KEY", keyRow.withTrimmedLeft (12), juce::Justification::centredLeft);
    const int key = proc.dispKey.load();
    g.setColour (key >= 0 ? chordC : dim.withAlpha (0.6f));
    g.setFont (uiFont (15.0f, true));
    g.drawText (key >= 0 ? juce::String (dkc::keyName (key)) : juce::String ("listening..."),
                keyRow.withTrimmedLeft (50), juce::Justification::centredLeft);
    r.removeFromTop (16);

    // input level
    auto lvl = r.removeFromTop (12);
    g.setColour (dim);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("IN", lvl.removeFromLeft (22), juce::Justification::centredLeft);
    g.setColour (panelHi);
    g.fillRoundedRectangle (lvl, 4.0f);
    const float gateDb = proc.apvts.getRawParameterValue ("gate")->load();
    const float norm = juce::jlimit (0.0f, 1.0f, (smoothLevel + 80.0f) / 80.0f);
    const float gate = juce::jlimit (0.0f, 1.0f, (gateDb + 80.0f) / 80.0f);
    g.setColour (smoothLevel > gateDb ? accent : dim);
    g.fillRoundedRectangle (lvl.withWidth (lvl.getWidth() * norm), 4.0f);
    g.setColour (warn);
    g.fillRect (lvl.getX() + lvl.getWidth() * gate - 1, lvl.getY() - 2, 2.0f, lvl.getHeight() + 4);
}

void DKCChordsEditor::drawRoll (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto area = r.reduced (14);
    g.setColour (dim);
    g.setFont (uiFont (11.5f, true));
    g.drawText ("DETECTED NOTES  /  CHORDS", area.removeFromTop (16), juce::Justification::centredLeft);
    auto labelStrip = area.removeFromTop (18);
    area.removeFromTop (2);

    const int N = DKCChordsProcessor::historySize;
    const int w = proc.historyWrite.load();

    std::vector<uint64_t> los ((size_t) N), his ((size_t) N);
    std::vector<int> chords ((size_t) N);
    int lo = 200, hi = -1;
    for (int i = 0; i < N; ++i)
    {
        auto& col = proc.history[(size_t) ((w + i) % N)];
        los[(size_t) i] = col.lo.load(); his[(size_t) i] = col.hi.load(); chords[(size_t) i] = col.chord.load();
        for (int m = 0; m < 128; ++m)
            if (((m < 64 ? los[(size_t) i] : his[(size_t) i]) >> (m & 63)) & 1) { lo = juce::jmin (lo, m); hi = juce::jmax (hi, m); }
    }
    if (hi < 0) { lo = 48; hi = 72; }
    const float centre = (lo + hi) * 0.5f;
    const float span = juce::jmax (24.0f, (float) (hi - lo) + 6.0f);
    const float bottom = std::floor (centre - span * 0.5f), top = bottom + std::ceil (span);

    auto yFor = [&] (float m) { return area.getBottom() - (m - bottom) / (top - bottom) * area.getHeight(); };
    const float rowH = area.getHeight() / (top - bottom);

    for (int m = (int) bottom; m < (int) top; ++m)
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
            g.setFont (uiFont (10.0f));
            g.drawText (noteName (m), (int) area.getX() + 4, (int) yFor ((float) m) - 13, 40, 12, juce::Justification::left);
        }
    }

    const float dx = area.getWidth() / (float) N;

    // chord change markers
    const auto sp = spelling();
    float lastLabelX = -1000.0f;
    for (int i = 0; i < N; ++i)
    {
        const bool change = i == 0 ? false : chords[(size_t) i] != chords[(size_t) i - 1];
        if (! change) continue;
        const auto c = dkc::Chord::unpack (chords[(size_t) i]);
        const float x = area.getX() + i * dx;
        g.setColour (chordC.withAlpha (0.35f));
        g.fillRect (x, labelStrip.getY(), 1.0f, area.getBottom() - labelStrip.getY());
        if (! c.isNone() && x - lastLabelX > 46.0f)
        {
            g.setColour (chordC);
            g.setFont (uiFont (12.0f, true));
            g.drawText (c.name (sp), (int) x + 4, (int) labelStrip.getY(), 80, (int) labelStrip.getHeight(), juce::Justification::centredLeft);
            lastLabelX = x;
        }
    }

    // note blocks
    for (int m = juce::jmax (0, (int) bottom); m < juce::jmin (128, (int) top); ++m)
    {
        int runStart = -1;
        for (int i = 0; i <= N; ++i)
        {
            const bool on = i < N && (((m < 64 ? los[(size_t) i] : his[(size_t) i]) >> (m & 63)) & 1);
            if (on && runStart < 0) runStart = i;
            if (! on && runStart >= 0)
            {
                auto box = juce::Rectangle<float> (area.getX() + runStart * dx, yFor ((float) m + 1),
                                                   juce::jmax (2.0f, (i - runStart) * dx), rowH).reduced (0, 0.5f);
                g.setColour (accent.withAlpha (0.3f));
                g.fillRoundedRectangle (box, 2.0f);
                g.setColour (accent);
                g.drawRoundedRectangle (box, 2.0f, 1.0f);
                runStart = -1;
            }
        }
    }
}

void DKCChordsEditor::drawChroma (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto area = r.reduced (12, 8);
    const auto chord = dkc::Chord::unpack (proc.dispChord.load());
    const auto sp = spelling();
    const float cw = area.getWidth() / 12.0f;
    for (int i = 0; i < 12; ++i)
    {
        auto cell = juce::Rectangle<float> (area.getX() + i * cw, area.getY(), cw, area.getHeight()).reduced (3, 0);
        auto lab = cell.removeFromBottom (14);
        const float v = juce::jlimit (0.0f, 1.0f, proc.dispChroma[(size_t) i].load());
        g.setColour (panelHi);
        g.fillRoundedRectangle (cell, 3.0f);
        const bool inChord = chordContains (chord, i);
        g.setColour (inChord ? accent : dim.withAlpha (0.7f));
        g.fillRoundedRectangle (cell.removeFromBottom (cell.getHeight() * v), 3.0f);
        g.setColour (inChord ? text : dim);
        g.setFont (uiFont (10.0f, inChord));
        g.drawText (dkc::pitchClassName (i, sp), lab, juce::Justification::centred);
    }
}

void DKCChordsEditor::drawProgression (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto area = r.reduced (14, 10);
    g.setColour (dim);
    g.setFont (uiFont (11.5f, true));
    g.drawText ("PROGRESSION", area.removeFromTop (14), juce::Justification::centredLeft);
    area.removeFromTop (6);

    const int count = proc.progressionCount.load();
    std::vector<dkc::Chord> list;
    for (int i = juce::jmax (0, count - DKCChordsProcessor::progressionSize); i < count; ++i)
    {
        const auto c = dkc::Chord::unpack (proc.progression[(size_t) (i % DKCChordsProcessor::progressionSize)].load());
        if (! c.isNone()) list.push_back (c);
    }
    constexpr int shown = 8;
    if ((int) list.size() > shown) list.erase (list.begin(), list.end() - shown);

    const auto sp = spelling();
    const float pw = area.getWidth() / (float) shown;
    if (list.empty())
    {
        g.setColour (dim.withAlpha (0.6f));
        g.setFont (uiFont (13.0f));
        g.drawText ("chords will appear here as they change", area, juce::Justification::centredLeft);
        return;
    }
    for (size_t i = 0; i < list.size(); ++i)
    {
        auto pill = juce::Rectangle<float> (area.getX() + (float) i * pw, area.getY(), pw, area.getHeight()).reduced (3, 0);
        const bool newest = i + 1 == list.size();
        g.setColour (newest ? chordC.withAlpha (0.22f) : panelHi);
        g.fillRoundedRectangle (pill, 6.0f);
        g.setColour (newest ? chordC : line);
        g.drawRoundedRectangle (pill, 6.0f, 1.2f);
        g.setColour (newest ? text : text.withAlpha (0.75f));
        g.setFont (uiFont (15.0f, true));
        g.drawFittedText (list[i].name (sp), pill.toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }
}

void DKCChordsEditor::resized()
{
    const float W = (float) getWidth();
    chordArea  = { 16, 76, 300, 250 };
    rollArea   = { 328, 76, W - 344, 250 };
    chromaArea = { 16, 338, 300, 74 };
    progArea   = { 328, 338, W - 344, 74 };
    knobPanel  = { 16, 424, W - 32, 124 };
    barPanel   = { 16, 556, W - 32, 50 };

    auto row = knobPanel.toNearestInt().reduced (10, 8);
    auto comboCol = row.removeFromRight (190);
    const int kw = row.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto cell = row.removeFromLeft (kw);
        k.label.setBounds (cell.removeFromTop (16));
        k.slider.setBounds (cell.reduced (4, 0));
    }
    for (auto& c : combos)
    {
        auto rr = comboCol.removeFromTop (27);
        c.label.setBounds (rr.removeFromLeft (76));
        c.box.setBounds (rr.reduced (0, 2));
    }

    auto bar = barPanel.toNearestInt().reduced (10, 8);
    dynVelBtn.setBounds (bar.removeFromLeft (124)); bar.removeFromLeft (8);
    bassBtn.setBounds (bar.removeFromLeft (122));   bar.removeFromLeft (8);
    thruBtn.setBounds (bar.removeFromLeft (118));   bar.removeFromLeft (16);
    saveBtn.setBounds (bar.removeFromRight (96));   bar.removeFromRight (8);
    clearBtn.setBounds (bar.removeFromRight (72));  bar.removeFromRight (8);
    recBtn.setBounds (bar.removeFromLeft (84));     bar.removeFromLeft (8);
    dragPad.setBounds (bar);
}
