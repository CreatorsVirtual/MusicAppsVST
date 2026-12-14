#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "HostWindow.h"

WebAppEditor::WebAppEditor (WebAppProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    const auto text = juce::Colour (0xffd8d8d8);

    title.setText (juce::String (JucePlugin_Name) + "  |  VST3 bridge", juce::dontSendNotification);
    title.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (title);

    clockButton.setTooltip ("Send Studio One's tempo, start/stop and MIDI clock to the app (MIDI input 'Host MIDI In').");
    clockButton.setToggleState (proc.hostClock.load(), juce::dontSendNotification);
    clockButton.onClick = [this] { proc.hostClock.store (clockButton.getToggleState()); };
    addAndMakeVisible (clockButton);

    hwButton.setTooltip ("Also show real MIDI ports inside the app (needs Reload). Ports already opened by Studio One can't be shared.");
    updateHwButton();
    hwButton.onClick = [this]
    {
        proc.hardwareMidi = hwButton.getToggleState();
        proc.reloadApp();
    };
    addAndMakeVisible (hwButton);

    offsetLabel.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (offsetLabel);
    offsetSlider.setRange (-150.0, 150.0, 1.0);
    offsetSlider.setTextValueSuffix (" ms");
    offsetSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    offsetSlider.setTooltip ("Shifts MIDI sent from the app to Studio One. Negative = earlier (use about -60 ms for STRATA-16 slaved to host clock).");
    offsetSlider.setValue (proc.offsetMs.load(), juce::dontSendNotification);
    offsetSlider.onValueChange = [this] { proc.offsetMs.store ((float) offsetSlider.getValue()); };
    addAndMakeVisible (offsetSlider);

    reloadButton.setTooltip ("Restart the app page with this instance's saved data.");
    reloadButton.onClick = [this] { proc.reloadApp(); };
    addAndMakeVisible (reloadButton);

    folderButton.setTooltip ("Open the folder with this app's files (extracted app, logs).");
    folderButton.onClick = [this]
    {
        auto f = proc.getDataFolder();
        f.createDirectory();
        f.startAsProcess();
    };
    addAndMakeVisible (folderButton);

    addAndMakeVisible (appArea);

    setResizable (true, true);
    setResizeLimits (640, 420, 3840, 2160);
    setSize (proc.editorWidth, proc.editorHeight);

    proc.ensureHostWindow();
    startTimerHz (15);
}

WebAppEditor::~WebAppEditor()
{
    stopTimer();
    // Must happen while the editor's native window still exists.
    if (auto* host = proc.getHostWindow())
        host->undock();
}

void WebAppEditor::updateHwButton()
{
    hwButton.setToggleState (proc.hardwareMidi, juce::dontSendNotification);
}

void WebAppEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff121212));
    g.setColour (juce::Colour (0xff1e1e1e));
    g.fillRect (getLocalBounds().removeFromTop (toolbarHeight));
    g.setColour (juce::Colour (0xff333333));
    g.drawHorizontalLine (toolbarHeight - 1, 0.0f, (float) getWidth());
}

void WebAppEditor::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop (toolbarHeight).reduced (6, 3);

    title.setBounds (bar.removeFromLeft (230));
    folderButton.setBounds (bar.removeFromRight (90));
    bar.removeFromRight (6);
    reloadButton.setBounds (bar.removeFromRight (70));
    bar.removeFromRight (10);
    offsetSlider.setBounds (bar.removeFromRight (190));
    offsetLabel.setBounds (bar.removeFromRight (48));
    bar.removeFromRight (6);
    hwButton.setBounds (bar.removeFromRight (124));
    clockButton.setBounds (bar.removeFromRight (104));

    appArea.setBounds (r);

    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();

    if (auto* host = proc.getHostWindow())
        host->updateDock (appArea);
}

void WebAppEditor::timerCallback()
{
    auto* host = proc.getHostWindow();
    if (host == nullptr || getPeer() == nullptr || appArea.getWidth() <= 0)
        return;

    if (! host->isDocked()) host->dockInto (appArea);
    else                    host->updateDock (appArea);   // follows DPI / window moves between monitors

    if (clockButton.getToggleState() != proc.hostClock.load())
        clockButton.setToggleState (proc.hostClock.load(), juce::dontSendNotification);
    if (hwButton.getToggleState() != proc.hardwareMidi)
        updateHwButton();
}
