#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

class WebAppProcessor;
class RenderStore;

/** Bottom bar listing exported files; each chip drags its file(s) onto a Studio One track. */
class RendersBar : public juce::Component,
                   private juce::ChangeListener
{
public:
    explicit RendersBar (WebAppProcessor&);
    ~RendersBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    struct Chip : public juce::Component, public juce::SettableTooltipClient
    {
        Chip (RendersBar& o, int idx) : owner (o), index (idx) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override  { dragging = false; }
        RendersBar& owner;
        int index;
        bool dragging = false;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    WebAppProcessor& proc;
    juce::Viewport viewport;
    juce::Component strip;
    juce::OwnedArray<Chip> chips;
    juce::TextButton folderButton { "Folder" }, clearButton { "Clear" };

    friend struct Chip;
};

class WebAppEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit WebAppEditor (WebAppProcessor&);
    ~WebAppEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateHwButton();
    void applySkinColours();

    WebAppProcessor& proc;

    juce::Label title;
    juce::ToggleButton clockButton { "Host clock" }, hwButton { "Hardware MIDI" };
    juce::Label offsetLabel { {}, "Offset" };
    juce::Slider offsetSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::ComboBox skinBox;
    juce::TextButton reloadButton { "Reload" }, folderButton { "Data folder" };
    juce::Component appArea;
    RendersBar rendersBar;
    juce::TooltipWindow tooltips { this, 600 };
    int lastSkinChange = -1;

    static constexpr int toolbarHeight = 30, rendersHeight = 34;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WebAppEditor)
};
