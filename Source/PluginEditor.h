#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

class WebAppProcessor;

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

    WebAppProcessor& proc;

    juce::Label title;
    juce::ToggleButton clockButton { "Host clock" }, hwButton { "Hardware MIDI" };
    juce::Label offsetLabel { {}, "Offset" };
    juce::Slider offsetSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextButton reloadButton { "Reload" }, folderButton { "Data folder" };
    juce::Component appArea;

    static constexpr int toolbarHeight = 30;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WebAppEditor)
};
