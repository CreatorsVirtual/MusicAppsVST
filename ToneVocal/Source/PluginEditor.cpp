#include "PluginEditor.h"
#include "Skins.h"
#include <ToneVocalSkins.h>

#include <cmath>

using namespace juce;

namespace tv
{
Font uiFont (float height, bool bold)
{
   #if JUCE_MAJOR_VERSION >= 8
    return Font (FontOptions (height, bold ? Font::bold : Font::plain));
   #else
    return Font (height, bold ? Font::bold : Font::plain);
   #endif
}

static String midiName (float midi)
{
    const int n = (int) std::lround (midi);
    return String (ScaleQuantizer::noteName (n)) + String (n / 12 - 1);
}

static bool isBlackKey (int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }

// ============================================================================
void Palette::applyCurrentSkin()
{
    auto& sk = ma::Skins::get();
    if (! sk.isLoaded())
        sk.loadDefinitions (String::fromUTF8 (ToneVocalSkins::skins_json, ToneVocalSkins::skins_jsonSize));

    bg      = sk.colour ("bg",      Colour (0xff111316));
    panel   = sk.colour ("panel",   Colour (0xff1a1d22));
    edge    = sk.colour ("line",    Colour (0xff2a2e35));
    well    = sk.colour ("bg2",     Colour (0xff0c0e10));
    text    = sk.colour ("text",    Colour (0xffe6e8eb));
    textDim = sk.colour ("dim",     Colour (0xff8b929c));
    accent  = sk.colour ("accent",  Colour (0xffffb23f));
    input   = sk.colour ("accent2", Colour (0xff6fc3df));
    ok      = sk.colour ("ok",      Colour (0xff7bd88f));
    warn    = sk.colour ("bad",     Colour (0xffff6b5b));
}

ToneVocalLookAndFeel::ToneVocalLookAndFeel()
{
    refreshColours();
}

void ToneVocalLookAndFeel::refreshColours()
{
    setColour (ResizableWindow::backgroundColourId, Palette::bg);
    setColour (Slider::textBoxTextColourId, Palette::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, Palette::accent.withAlpha (0.3f));
    setColour (ComboBox::backgroundColourId, Palette::well);
    setColour (ComboBox::textColourId, Palette::text);
    setColour (ComboBox::outlineColourId, Palette::edge);
    setColour (ComboBox::arrowColourId, Palette::textDim);
    setColour (PopupMenu::backgroundColourId, Palette::panel);
    setColour (PopupMenu::textColourId, Palette::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Palette::accent.withAlpha (0.18f));
    setColour (PopupMenu::highlightedTextColourId, Palette::text);
    setColour (Label::textColourId, Palette::text);
    setColour (TextEditor::backgroundColourId, Palette::well);
    setColour (TextEditor::textColourId, Palette::text);
    setColour (TextEditor::highlightColourId, Palette::accent.withAlpha (0.3f));
    setColour (TextEditor::outlineColourId, Palette::edge);
    setColour (TextEditor::focusedOutlineColourId, Palette::accent);
    setColour (CaretComponent::caretColourId, Palette::accent);
}

void ToneVocalLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                             float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f * uiScale);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float lineW = jmax (2.0f, radius * 0.11f);
    const float arcR = radius - lineW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const bool enabled = slider.isEnabled();

    Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Palette::well);
    g.strokePath (track, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        Path value;
        value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (enabled ? Palette::accent : Palette::textDim);
        g.strokePath (value, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float bodyR = radius * 0.70f;
    g.setGradientFill (ColourGradient (Colour (0xff2c3038), c.x, c.y - bodyR, Colour (0xff15171b), c.x, c.y + bodyR, false));
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (Palette::edge);
    g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    const Point<float> dir (std::sin (angle), -std::cos (angle));
    g.setColour (Palette::text);
    g.drawLine (Line<float> (c + dir * (bodyR * 0.25f), c + dir * (bodyR * 0.85f)), jmax (1.5f, lineW * 0.55f));
}

void ToneVocalLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto b = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    const float corner = 4.0f * uiScale;
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (b, corner);
    g.setColour (box.hasKeyboardFocus (true) ? Palette::accent : box.findColour (ComboBox::outlineColourId));
    g.drawRoundedRectangle (b, corner, 1.0f);

    const float ax = (float) w - (float) h * 0.55f, ay = (float) h * 0.5f, s = (float) h * 0.12f;
    Path arrow;
    arrow.startNewSubPath (ax - s, ay - s * 0.5f);
    arrow.lineTo (ax, ay + s * 0.5f);
    arrow.lineTo (ax + s, ay - s * 0.5f);
    g.setColour (box.findColour (ComboBox::arrowColourId));
    g.strokePath (arrow, PathStrokeType (1.5f * uiScale, PathStrokeType::curved, PathStrokeType::rounded));
}

void ToneVocalLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& button, bool highlighted, bool)
{
    const auto b = button.getLocalBounds().toFloat();
    const bool on = button.getToggleState();
    const Colour led = Colour::fromString (button.getProperties().getWithDefault ("ledColour", Palette::accent.toString()).toString());

    g.setColour (Palette::well);
    g.fillRoundedRectangle (b.reduced (0.5f), 4.0f * uiScale);
    g.setColour (highlighted ? Palette::textDim : Palette::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f * uiScale, 1.0f);

    const float d = b.getHeight() * 0.32f;
    const Rectangle<float> ledR (b.getX() + 9.0f * uiScale, b.getCentreY() - d * 0.5f, d, d);
    if (on)
    {
        g.setColour (led.withAlpha (0.25f));
        g.fillEllipse (ledR.expanded (d * 0.45f));
    }
    g.setColour (on ? led : Palette::edge);
    g.fillEllipse (ledR);

    g.setColour (on ? Palette::text : Palette::textDim);
    g.setFont (uiFont (11.0f * uiScale, true));
    g.drawText (button.getButtonText(), b.withTrimmedLeft (ledR.getRight() - b.getX() + 7.0f * uiScale),
                Justification::centredLeft, false);
}

// ============================================================================
Knob::Knob (AudioProcessorValueTreeState& state, const String& paramId, const String& t, bool bipolar, bool isLarge)
    : title (t.toUpperCase()), large (isLarge)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setDoubleClickReturnValue (true, (double) state.getParameter (paramId)->convertFrom0to1 (state.getParameter (paramId)->getDefaultValue()));
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
}

void Knob::paint (Graphics& g)
{
    g.setColour (Palette::textDim);
    g.setFont (uiFont ((large ? 11.5f : 10.5f) * scale, true));
    g.drawText (title, getLocalBounds().removeFromTop (roundToInt (18.0f * scale)), Justification::centred, false);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (roundToInt (18.0f * scale));
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, r.getWidth(), roundToInt (18.0f * scale));
    slider.setBounds (r);
}

// ============================================================================
PianoStrip::PianoStrip (ToneVocalAudioProcessor& p) : proc (p)
{
    setRepaintsOnMouseActivity (false);
}

Rectangle<float> PianoStrip::keyBounds (int pc) const
{
    static const int whiteIndex[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    static const float blackCentre[12] = { 0, 1, 0, 2, 0, 0, 4, 0, 5, 0, 6, 0 };

    const auto b = getLocalBounds().toFloat();
    const float ww = b.getWidth() / 7.0f;
    if (! isBlackKey (pc))
        return { b.getX() + (float) whiteIndex[pc] * ww, b.getY(), ww, b.getHeight() };

    const float bw = ww * 0.58f;
    return { b.getX() + blackCentre[pc] * ww - bw * 0.5f, b.getY(), bw, b.getHeight() * 0.6f };
}

int PianoStrip::pcAt (Point<float> p) const
{
    for (int pc : { 1, 3, 6, 8, 10 })
        if (keyBounds (pc).contains (p)) return pc;
    for (int pc : { 0, 2, 4, 5, 7, 9, 11 })
        if (keyBounds (pc).contains (p)) return pc;
    return -1;
}

void PianoStrip::setLiveNotes (int newIn, int newOut, bool voiced)
{
    const auto mask = proc.getScaleMask();
    const auto byp = proc.getBypassMask();
    if (newIn != inPc || newOut != outPc || voiced != live || mask != shownMask || byp != shownBypass)
    {
        inPc = newIn; outPc = newOut; live = voiced;
        repaint();
    }
}

void PianoStrip::paint (Graphics& g)
{
    shownMask = proc.getScaleMask();
    shownBypass = proc.getBypassMask();
    const float s = (float) getHeight() / 80.0f;

    auto drawKey = [&] (int pc)
    {
        const bool black = isBlackKey (pc);
        const bool inScale = (shownMask >> pc) & 1;
        const bool bypassed = (shownBypass >> pc) & 1;
        const auto r = keyBounds (pc).reduced (black ? 0.0f : 1.5f * s, 0.0f).withTrimmedBottom (black ? 0.0f : 0.0f);

        Colour fill = black ? (inScale ? Colour (0xff7d848e) : Colour (0xff15171a))
                            : (inScale ? Colour (0xffd9dde3) : Colour (0xff272b31));
        if (live && pc == outPc) fill = Palette::accent;

        g.setColour (fill);
        g.fillRoundedRectangle (r, 3.0f * s);
        g.setColour (Palette::well);
        g.drawRoundedRectangle (r, 3.0f * s, 1.0f);

        if (live && pc == inPc)
        {
            g.setColour (Palette::input);
            g.drawRoundedRectangle (r.reduced (2.0f * s), 3.0f * s, 2.5f * s);
        }

        const bool lightFill = fill.getPerceivedBrightness() > 0.5f;
        g.setColour (lightFill ? Colour (0xff111316) : Palette::textDim);
        g.setFont (uiFont ((black ? 9.5f : 11.0f) * s, true));
        const auto labelR = r.withTrimmedTop (r.getHeight() - 20.0f * s);
        g.drawText (ScaleQuantizer::noteName (pc), labelR, Justification::centred, false);

        if (bypassed)
        {
            const auto tag = Rectangle<float> (r.getCentreX() - 13.0f * s, r.getY() + 6.0f * s, 26.0f * s, 13.0f * s);
            g.setColour (Palette::warn);
            g.fillRoundedRectangle (tag, 2.0f * s);
            g.setColour (Palette::bg);
            g.setFont (uiFont (8.5f * s, true));
            g.drawText ("BYP", tag, Justification::centred, false);
        }
    };

    for (int pc : { 0, 2, 4, 5, 7, 9, 11 }) drawKey (pc);
    for (int pc : { 1, 3, 6, 8, 10 })       drawKey (pc);
}

void PianoStrip::setParam (const String& id, float value01)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (value01);
        p->endChangeGesture();
    }
}

void PianoStrip::mouseDown (const MouseEvent& e)
{
    const int pc = pcAt (e.position);
    if (pc < 0) return;

    if (e.mods.isPopupMenu() || e.mods.isShiftDown())
    {
        const bool cur = (proc.getBypassMask() >> pc) & 1;
        setParam ("byp" + String (pc), cur ? 0.0f : 1.0f);
    }
    else
    {
        const auto mask = proc.getScaleMask();
        if (proc.getScaleType() != ScaleType::Custom)
        {
            // First edit: seed Custom from the scale currently shown.
            for (int i = 0; i < 12; ++i)
                setParam ("note" + String (i), ((mask >> i) & 1) ? 1.0f : 0.0f);
            if (auto* sp = proc.apvts.getParameter ("scale"))
                setParam ("scale", sp->convertTo0to1 ((float) ScaleType::Custom));
        }
        const bool cur = (mask >> pc) & 1;
        setParam ("note" + String (pc), cur ? 0.0f : 1.0f);
    }
    repaint();
}

// ============================================================================
void CentsMeter::setValues (float c, float in, float out, float f, bool v, bool b)
{
    cents = c; inMidi = in; outMidi = out; hz = f; voiced = v; bypassed = b;
    repaint();
}

void CentsMeter::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float s = scale;
    const float radius = jmin (b.getWidth() * 0.40f, b.getHeight() * 0.56f);
    const Point<float> c (b.getCentreX(), b.getY() + radius + 14.0f * s);
    const float span = MathConstants<float>::pi * 0.42f; // +/-75 degrees
    auto angleFor = [span] (float ct) { return jlimit (-1.0f, 1.0f, ct / 50.0f) * span; };
    auto polar = [&] (float a, float r) { return c + Point<float> (std::sin (a), -std::cos (a)) * r; };

    Path arc;
    arc.addCentredArc (c.x, c.y, radius, radius, 0.0f, -span, span, true);
    g.setColour (Palette::well);
    g.strokePath (arc, PathStrokeType (8.0f * s, PathStrokeType::curved, PathStrokeType::butt));

    Path zone;
    zone.addCentredArc (c.x, c.y, radius, radius, 0.0f, angleFor (-5.0f), angleFor (5.0f), true);
    g.setColour (Palette::ok.withAlpha (0.55f));
    g.strokePath (zone, PathStrokeType (8.0f * s, PathStrokeType::curved, PathStrokeType::butt));

    g.setFont (uiFont (9.5f * s));
    for (int t = -50; t <= 50; t += 10)
    {
        const float a = angleFor ((float) t);
        const bool major = t % 25 == 0;
        g.setColour (major ? Palette::textDim : Palette::edge);
        g.drawLine (Line<float> (polar (a, radius - 10.0f * s), polar (a, radius - (major ? 18.0f : 14.0f) * s)), 1.2f);
        if (major)
        {
            const auto p = polar (a, radius - 30.0f * s);
            g.drawText ((t > 0 ? "+" : "") + String (t), Rectangle<float> (28.0f * s, 12.0f * s).withCentre (p), Justification::centred, false);
        }
    }

    const bool active = voiced && ! bypassed;
    const float na = angleFor (active ? cents : 0.0f);
    g.setColour (active ? Palette::accent : Palette::edge);
    g.drawLine (Line<float> (polar (na, radius * 0.18f), polar (na, radius + 4.0f * s)), 2.5f * s);
    g.fillEllipse (Rectangle<float> (9.0f * s, 9.0f * s).withCentre (c));

    // Output note, large
    g.setColour (active ? Palette::accent : Palette::textDim);
    g.setFont (uiFont (34.0f * s, true));
    g.drawText (active ? midiName (outMidi) : String ("--"),
                Rectangle<float> (b.getX(), c.y - radius * 0.62f, b.getWidth(), 40.0f * s), Justification::centred, false);

    // Readout row
    auto row = Rectangle<float> (b.getX() + 6.0f * s, b.getBottom() - 22.0f * s, b.getWidth() - 12.0f * s, 18.0f * s);
    g.setFont (uiFont (11.5f * s, true));
    g.setColour (Palette::input);
    const String inText = voiced ? "IN  " + midiName (inMidi) + "  " + String (hz, 1) + " Hz" : String ("IN  no signal");
    g.drawText (inText, row, Justification::centredLeft, false);
    g.setColour (active ? Palette::text : Palette::textDim);
    g.drawText (active ? ((cents > 0 ? "+" : "") + String (cents, 0) + " ct") : String (bypassed ? "BYPASSED" : "0 ct"),
                row, Justification::centredRight, false);
}
} // namespace tv

// ============================================================================
ToneVocalAudioProcessorEditor::ToneVocalAudioProcessorEditor (ToneVocalAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), piano (p),
      retune (p.apvts, "retune", "Retune Speed", false, true),
      humanize (p.apvts, "humanize", "Humanize", false, true),
      formant (p.apvts, "formant", "Formant", true, true),
      mix (p.apvts, "mix", "Mix", false, true),
      transpose (p.apvts, "transpose", "Transpose", true),
      detLow (p.apvts, "detLow", "Track Low"),
      detHigh (p.apvts, "detHigh", "Track High"),
      vibRate (p.apvts, "vibRate", "Rate"),
      vibDepth (p.apvts, "vibDepth", "Depth"),
      clarity (p.apvts, "clarity", "Clarity"),
      punch (p.apvts, "punch", "Punch"),
      inGain (p.apvts, "inGain", "Input", true),
      outGain (p.apvts, "outGain", "Output", true)
{
    tv::Palette::applyCurrentSkin();
    lnf.refreshColours();
    setLookAndFeel (&lnf);

    skinBox.addItemList (ma::Skins::get().getNames(), 1);
    skinBox.setTooltip ("Skin (shared with the MusicApps plugins)");
    skinBox.onChange = [this]
    {
        const auto ids = ma::Skins::get().getIds();
        const int i = skinBox.getSelectedItemIndex();
        if (isPositiveAndBelow (i, ids.size()))
            ma::Skins::get().setCurrentId (ids[i]);
    };
    addAndMakeVisible (skinBox);

    keyBox.addItemList (ToneVocalAudioProcessor::keyNames(), 1);
    scaleBox.addItemList (ToneVocalAudioProcessor::scaleNames(), 1);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);
    keyAtt   = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "key", keyBox);
    scaleAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "scale", scaleBox);

    bypassButton.getProperties().set ("ledColour", tv::Palette::warn.toString());
    addAndMakeVisible (bypassButton);
    addAndMakeVisible (formantCorrButton);
    bypassAtt      = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "bypass", bypassButton);
    formantCorrAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "formantCorr", formantCorrButton);

    addAndMakeVisible (piano);
    addAndMakeVisible (centsMeter);
    for (auto* k : { &retune, &humanize, &formant, &mix, &transpose, &detLow, &detHigh,
                     &vibRate, &vibDepth, &clarity, &punch, &inGain, &outGain })
        addAndMakeVisible (k);

    setResizable (true, true);
    setResizeLimits (baseW * 4 / 5, baseH * 4 / 5, baseW * 8 / 5, baseH * 8 / 5);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);

    startTimerHz (30);
}

ToneVocalAudioProcessorEditor::~ToneVocalAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ToneVocalAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    lnf.uiScale = s;
    auto R = [s] (float x, float y, float w, float h) { return Rectangle<float> (x * s, y * s, w * s, h * s); };
    auto place = [] (Component& c, Rectangle<float> r) { c.setBounds (r.toNearestInt()); };

    place (skinBox,      R (190, 14, 120, 28));
    place (keyBox,       R (318, 14, 92, 28));
    place (scaleBox,     R (418, 14, 180, 28));
    place (bypassButton, R (786, 14, 94, 28));

    pianoPanel = R (20, 60, 860, 120);
    place (piano, R (32, 90, 836, 80));

    meterPanel = R (20, 192, 330, 200);
    centsMeter.setScale (s);
    place (centsMeter, R (30, 216, 310, 168));

    mainPanel = R (362, 192, 518, 200);
    place (formantCorrButton, R (716, 200, 154, 22));
    tv::Knob* big[] = { &retune, &humanize, &formant, &mix };
    for (int i = 0; i < 4; ++i)
    {
        big[i]->setScale (s);
        place (*big[i], R (374.0f + (float) i * 124.0f, 232, 120, 150));
    }

    const float gx[4] = { 20, 302, 498, 694 };
    const float gw[4] = { 270, 184, 184, 184 };
    std::vector<std::vector<tv::Knob*>> groups { { &transpose, &detLow, &detHigh }, { &vibRate, &vibDepth },
                                                 { &clarity, &punch }, { &inGain, &outGain } };
    for (size_t gi = 0; gi < 4; ++gi)
    {
        groupPanels[gi] = R (gx[gi], 404, gw[gi], 140);
        for (size_t k = 0; k < groups[gi].size(); ++k)
        {
            groups[gi][k]->setScale (s);
            place (*groups[gi][k], R (gx[gi] + 8.0f + (float) k * 86.0f, 428, 84, 110));
        }
    }

    sendLookAndFeelChange();
}

void ToneVocalAudioProcessorEditor::paint (Graphics& g)
{
    using namespace tv;
    const float s = lnf.uiScale;
    g.fillAll (Palette::bg);

    g.setColour (Palette::text);
    g.setFont (uiFont (22.0f * s, true));
    g.drawText ("ToneVocal", Rectangle<float> (20 * s, 10 * s, 160 * s, 24 * s), Justification::centredLeft, false);
    g.setColour (Palette::textDim);
    g.setFont (uiFont (9.5f * s, true));
    g.drawText ("CREATORS VIRTUAL", Rectangle<float> (21 * s, 34 * s, 160 * s, 12 * s), Justification::centredLeft, false);
    g.drawText ("LATENCY " + String (proc.getLatencyMs(), 1) + " ms",
                Rectangle<float> (620 * s, 14 * s, 150 * s, 28 * s), Justification::centredRight, false);

    auto drawPanel = [&] (Rectangle<float> r, const String& caption)
    {
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (r, 6.0f * s);
        g.setColour (Palette::edge);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f * s, 1.0f);
        g.setColour (Palette::textDim);
        g.setFont (uiFont (10.0f * s, true));
        g.drawText (caption, Rectangle<float> (r.getX() + 12 * s, r.getY() + 8 * s, r.getWidth() * 0.6f, 14 * s),
                    Justification::centredLeft, false);
    };

    drawPanel (pianoPanel, "SCALE  \xc2\xb7  CLICK TO EDIT, RIGHT-CLICK TO BYPASS A NOTE");
    drawPanel (meterPanel, "CORRECTION");
    drawPanel (mainPanel, "TUNING");
    const char* captions[] = { "PITCH", "VIBRATO", "ENHANCE", "LEVEL" };
    for (size_t i = 0; i < groupPanels.size(); ++i)
        drawPanel (groupPanels[i], captions[i]);

    // Legend
    const float ly = pianoPanel.getY() + 8 * s;
    float lx = pianoPanel.getRight() - 170 * s;
    g.setFont (uiFont (10.0f * s, true));
    g.setColour (Palette::input);
    g.drawRoundedRectangle (Rectangle<float> (lx, ly + 2 * s, 10 * s, 10 * s), 2 * s, 1.8f * s);
    g.drawText ("INPUT", Rectangle<float> (lx + 15 * s, ly, 50 * s, 14 * s), Justification::centredLeft, false);
    lx += 75 * s;
    g.setColour (Palette::accent);
    g.fillRoundedRectangle (Rectangle<float> (lx, ly + 2 * s, 10 * s, 10 * s), 2 * s);
    g.drawText ("OUTPUT", Rectangle<float> (lx + 15 * s, ly, 60 * s, 14 * s), Justification::centredLeft, false);
}

void ToneVocalAudioProcessorEditor::applySkin()
{
    tv::Palette::applyCurrentSkin();
    lnf.refreshColours();
    bypassButton.getProperties().set ("ledColour", tv::Palette::warn.toString());
    const auto ids = ma::Skins::get().getIds();
    skinBox.setSelectedItemIndex (jmax (0, ids.indexOf (ma::Skins::get().getCurrentId())), dontSendNotification);
    sendLookAndFeelChange();
    repaint();
}

void ToneVocalAudioProcessorEditor::timerCallback()
{
    if (const int sc = ma::Skins::get().getChangeCount(); sc != lastSkinChange)
    {
        lastSkinChange = sc;
        applySkin();
    }

    const bool voiced = proc.meter.voiced.load (std::memory_order_relaxed);
    const float inMidi = proc.meter.inputMidi.load (std::memory_order_relaxed);
    const float outMidi = proc.meter.outputMidi.load (std::memory_order_relaxed);
    const float hz = proc.meter.inputHz.load (std::memory_order_relaxed);
    const float cents = proc.meter.cents.load (std::memory_order_relaxed);
    const bool bypassed = bypassButton.getToggleState();

    needleCents += ((voiced ? cents : 0.0f) - needleCents) * 0.35f;

    auto pc = [] (float m) { const int n = (int) std::lround (m); return ((n % 12) + 12) % 12; };
    piano.setLiveNotes (pc (inMidi), pc (outMidi), voiced && ! bypassed);
    centsMeter.setValues (needleCents, inMidi, outMidi, hz, voiced, bypassed);
}
