#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace tv
{
namespace Palette
{
    // Mutable so the shared MusicApps skins can recolour the UI. The "Original" skin keeps these values.
    inline juce::Colour bg      { 0xff111316 };
    inline juce::Colour panel   { 0xff1a1d22 };
    inline juce::Colour edge    { 0xff2a2e35 };
    inline juce::Colour well    { 0xff0c0e10 };
    inline juce::Colour text    { 0xffe6e8eb };
    inline juce::Colour textDim { 0xff8b929c };
    inline juce::Colour accent  { 0xffffb23f }; // corrected output
    inline juce::Colour input   { 0xff6fc3df }; // detected input
    inline juce::Colour ok      { 0xff7bd88f };
    inline juce::Colour warn    { 0xffff6b5b };

    /** Loads the colours of the skin chosen in any MusicApps plugin (global setting). */
    void applyCurrentSkin();
}

juce::Font uiFont (float height, bool bold = false);

class ToneVocalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ToneVocalLookAndFeel();
    void refreshColours();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override  { return uiFont (13.0f * uiScale); }
    juce::Font getPopupMenuFont() override                 { return uiFont (14.0f * uiScale); }
    juce::Font getLabelFont (juce::Label&) override        { return uiFont (12.0f * uiScale); }

    float uiScale = 1.0f;
};

class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& title,
          bool bipolar = false, bool large = false);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setScale (float s) { scale = s; }

    juce::Slider slider;

private:
    juce::String title;
    bool large;
    float scale = 1.0f;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** One-octave keyboard: shows the active scale, the detected input note (outline)
    and the corrected output note (fill). Click edits the custom scale,
    right-click / shift-click toggles per-note bypass. */
class PianoStrip : public juce::Component
{
public:
    explicit PianoStrip (ToneVocalAudioProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void setLiveNotes (int inputPc, int outputPc, bool voiced);

private:
    juce::Rectangle<float> keyBounds (int pc) const;
    int pcAt (juce::Point<float>) const;
    void setParam (const juce::String& id, float value01);

    ToneVocalAudioProcessor& proc;
    int inPc = -1, outPc = -1;
    bool live = false;
    uint16_t shownMask = 0, shownBypass = 0;
};

class CentsMeter : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void setValues (float cents, float inMidi, float outMidi, float hz, bool voiced, bool bypassed);
    void setScale (float s) { scale = s; }

private:
    float cents = 0, inMidi = 0, outMidi = 0, hz = 0;
    bool voiced = false, bypassed = false;
    float scale = 1.0f;
};
} // namespace tv

class ToneVocalAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ToneVocalAudioProcessorEditor (ToneVocalAudioProcessor&);
    ~ToneVocalAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    static constexpr int baseW = 900, baseH = 560;

    ToneVocalAudioProcessor& proc;
    tv::ToneVocalLookAndFeel lnf;

    juce::ComboBox keyBox, scaleBox, skinBox;
    int lastSkinChange = -1;
    void applySkin();
    juce::ToggleButton bypassButton { "BYPASS" }, formantCorrButton { "FORMANT CORRECTION" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt, formantCorrAtt;

    tv::PianoStrip piano;
    tv::CentsMeter centsMeter;

    tv::Knob retune, humanize, formant, mix;
    tv::Knob transpose, detLow, detHigh;
    tv::Knob vibRate, vibDepth;
    tv::Knob clarity, punch;
    tv::Knob inGain, outGain;

    juce::Rectangle<float> pianoPanel, meterPanel, mainPanel;
    std::array<juce::Rectangle<float>, 4> groupPanels;
    float needleCents = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneVocalAudioProcessorEditor)
};
