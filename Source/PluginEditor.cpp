#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "HostWindow.h"
#include "Skins.h"

namespace
{
struct UiColours
{
    juce::Colour bg, bar, line, text, dim, accent, chip;
};

UiColours uiColours()
{
    auto& s = ma::Skins::get();
    UiColours c;
    c.bg     = s.colour ("bg",     juce::Colour (0xff121212));
    c.bar    = s.colour ("panel",  juce::Colour (0xff1e1e1e));
    c.line   = s.colour ("line",   juce::Colour (0xff333333));
    c.text   = s.colour ("text",   juce::Colour (0xffd8d8d8));
    c.dim    = s.colour ("dim",    juce::Colour (0xff8a8a8a));
    c.accent = s.colour ("accent", juce::Colour (0xffff7a1a));
    c.chip   = s.colour ("panel2", juce::Colour (0xff2a2a2a));
    return c;
}
} // namespace

//==============================================================================
RendersBar::RendersBar (WebAppProcessor& p) : proc (p)
{
    viewport.setViewedComponent (&strip, false);
    viewport.setScrollBarsShown (false, true, false, true);
    viewport.setScrollBarThickness (5);
    addAndMakeVisible (viewport);

    folderButton.setTooltip ("Open the Renders folder");
    folderButton.onClick = [this]
    {
        auto f = proc.getRenders().getRoot();
        f.createDirectory();
        f.startAsProcess();
    };
    clearButton.setTooltip ("Clear this list (files stay on disk)");
    clearButton.onClick = [this] { proc.getRenders().clear(); };
    addAndMakeVisible (folderButton);
    addAndMakeVisible (clearButton);

    proc.getRenders().addChangeListener (this);
    refresh();
}

RendersBar::~RendersBar()
{
    proc.getRenders().removeChangeListener (this);
}

void RendersBar::changeListenerCallback (juce::ChangeBroadcaster*) { refresh(); }

void RendersBar::refresh()
{
    chips.clear();
    const auto& items = proc.getRenders().getItems();
    const juce::Font font (juce::FontOptions (12.5f));
    int x = 0;
    for (int i = 0; i < items.size(); ++i)
    {
        auto* c = chips.add (new Chip (*this, i));
        const auto& it = items.getReference (i);
        const auto label = (it.isGroup ? juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xa4 ")) : juce::String()) + it.label;
        const int w = juce::jlimit (60, 260, juce::GlyphArrangement::getStringWidthInt (font, label) + 22);
        c->setBounds (x, 3, w, 22);
        c->setTooltip (it.paths.joinIntoString ("\n") + "\n\nDrag onto a Studio One track or instrument");
        strip.addAndMakeVisible (c);
        x += w + 6;
    }
    strip.setSize (juce::jmax (x, 1), 28);
    repaint();
}

void RendersBar::paint (juce::Graphics& g)
{
    const auto c = uiColours();
    g.fillAll (c.bar);
    g.setColour (c.line);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    g.setColour (c.dim);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("RENDERS", 8, 0, 70, getHeight(), juce::Justification::centredLeft);
    if (chips.isEmpty())
        g.drawText ("Exports from the app appear here - drag them onto Studio One tracks",
                    86, 0, juce::jmax (0, getWidth() - 250), getHeight(), juce::Justification::centredLeft);
}

void RendersBar::resized()
{
    auto r = getLocalBounds().reduced (4, 4);
    r.removeFromLeft (76);
    clearButton.setBounds (r.removeFromRight (56));
    r.removeFromRight (4);
    folderButton.setBounds (r.removeFromRight (62));
    r.removeFromRight (8);
    viewport.setBounds (r);
}

void RendersBar::Chip::paint (juce::Graphics& g)
{
    const auto c = uiColours();
    const auto& items = owner.proc.getRenders().getItems();
    if (! juce::isPositiveAndBelow (index, items.size())) return;
    const auto& it = items.getReference (index);

    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (isMouseOver() ? c.chip.brighter (0.15f) : c.chip);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (it.isGroup ? c.accent : c.line);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    g.setColour (c.text);
    g.setFont (juce::FontOptions (12.5f));
    const auto label = (it.isGroup ? juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xa4 ")) : juce::String()) + it.label;
    g.drawFittedText (label, getLocalBounds().reduced (9, 0), juce::Justification::centredLeft, 1);
}

void RendersBar::Chip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4) return;
    const auto& items = owner.proc.getRenders().getItems();
    if (! juce::isPositiveAndBelow (index, items.size())) return;
    dragging = true;
    owner.proc.dragFilesOut (items.getReference (index).paths);
}

//==============================================================================
WebAppEditor::WebAppEditor (WebAppProcessor& p)
    : AudioProcessorEditor (p), proc (p), rendersBar (p)
{
    title.setText (juce::String (JucePlugin_Name), juce::dontSendNotification);
    title.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    addAndMakeVisible (title);

    clockButton.setTooltip ("Send Studio One's tempo, start/stop and MIDI clock to the app (MIDI input 'Host MIDI In').");
    clockButton.setToggleState (proc.hostClock.load(), juce::dontSendNotification);
    clockButton.onClick = [this] { proc.hostClock.store (clockButton.getToggleState()); };
    addAndMakeVisible (clockButton);

    hwButton.setTooltip ("Also show real MIDI ports inside the app. Ports already opened by Studio One can't be shared.");
    updateHwButton();
    hwButton.onClick = [this]
    {
        proc.hardwareMidi = hwButton.getToggleState();
        proc.reloadApp();
    };
    addAndMakeVisible (hwButton);

    addAndMakeVisible (offsetLabel);
    offsetSlider.setRange (-150.0, 150.0, 1.0);
    offsetSlider.setTextValueSuffix (" ms");
    offsetSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    offsetSlider.setTooltip ("Shifts MIDI sent from the app to Studio One. Negative = earlier (about -60 ms for STRATA-16 on host clock).");
    offsetSlider.setValue (proc.offsetMs.load(), juce::dontSendNotification);
    offsetSlider.onValueChange = [this] { proc.offsetMs.store ((float) offsetSlider.getValue()); };
    addAndMakeVisible (offsetSlider);

    auto& skins = ma::Skins::get();
    skinBox.addItemList (skins.getNames(), 1);
    skinBox.setTooltip ("Skin for all MusicApps plugins and ToneVocal");
    skinBox.onChange = [this]
    {
        const auto ids = ma::Skins::get().getIds();
        const int i = skinBox.getSelectedItemIndex();
        if (juce::isPositiveAndBelow (i, ids.size()))
            ma::Skins::get().setCurrentId (ids[i]);
    };
    addAndMakeVisible (skinBox);

    reloadButton.setTooltip ("Reload the app with this instance's saved data.");
    reloadButton.onClick = [this] { proc.reloadApp(); };
    addAndMakeVisible (reloadButton);

    folderButton.setTooltip ("Open this app's data folder (renders, extracted app).");
    folderButton.onClick = [this]
    {
        auto f = proc.getDataFolder();
        f.createDirectory();
        f.startAsProcess();
    };
    addAndMakeVisible (folderButton);

    addAndMakeVisible (appArea);
    addAndMakeVisible (rendersBar);

    applySkinColours();

    setResizable (true, true);
    setResizeLimits (720, 460, 3840, 2160);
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

void WebAppEditor::applySkinColours()
{
    const auto c = uiColours();
    for (auto* l : { &title, &offsetLabel })
        l->setColour (juce::Label::textColourId, c.text);
    for (auto* b : { &clockButton, &hwButton })
    {
        b->setColour (juce::ToggleButton::textColourId, c.text);
        b->setColour (juce::ToggleButton::tickColourId, c.accent);
        b->setColour (juce::ToggleButton::tickDisabledColourId, c.dim);
    }
    offsetSlider.setColour (juce::Slider::thumbColourId, c.accent);
    offsetSlider.setColour (juce::Slider::trackColourId, c.accent.withAlpha (0.5f));
    offsetSlider.setColour (juce::Slider::backgroundColourId, c.line);
    offsetSlider.setColour (juce::Slider::textBoxTextColourId, c.text);
    offsetSlider.setColour (juce::Slider::textBoxOutlineColourId, c.line);
    skinBox.setColour (juce::ComboBox::backgroundColourId, c.chip);
    skinBox.setColour (juce::ComboBox::textColourId, c.text);
    skinBox.setColour (juce::ComboBox::outlineColourId, c.line);
    skinBox.setColour (juce::ComboBox::arrowColourId, c.dim);
    for (auto* t : { &reloadButton, &folderButton })
    {
        t->setColour (juce::TextButton::buttonColourId, c.chip);
        t->setColour (juce::TextButton::textColourOffId, c.text);
    }

    const auto ids = ma::Skins::get().getIds();
    skinBox.setSelectedItemIndex (juce::jmax (0, ids.indexOf (ma::Skins::get().getCurrentId())), juce::dontSendNotification);
    rendersBar.repaint();
    repaint();
}

void WebAppEditor::updateHwButton()
{
    hwButton.setToggleState (proc.hardwareMidi, juce::dontSendNotification);
}

void WebAppEditor::paint (juce::Graphics& g)
{
    const auto c = uiColours();
    g.fillAll (c.bg);
    g.setColour (c.bar);
    g.fillRect (getLocalBounds().removeFromTop (toolbarHeight));
    g.setColour (c.line);
    g.drawHorizontalLine (toolbarHeight - 1, 0.0f, (float) getWidth());
}

void WebAppEditor::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop (toolbarHeight).reduced (6, 3);
    rendersBar.setBounds (r.removeFromBottom (rendersHeight));

    title.setBounds (bar.removeFromLeft (170));
    folderButton.setBounds (bar.removeFromRight (84));
    bar.removeFromRight (6);
    reloadButton.setBounds (bar.removeFromRight (62));
    bar.removeFromRight (8);
    skinBox.setBounds (bar.removeFromRight (136));
    bar.removeFromRight (8);
    offsetSlider.setBounds (bar.removeFromRight (170));
    offsetLabel.setBounds (bar.removeFromRight (46));
    bar.removeFromRight (4);
    hwButton.setBounds (bar.removeFromRight (122));
    clockButton.setBounds (bar.removeFromRight (100));

    appArea.setBounds (r);

    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();

    if (auto* host = proc.getHostWindow())
        host->updateDock (appArea);
}

void WebAppEditor::timerCallback()
{
    const int skinChange = ma::Skins::get().getChangeCount();
    if (skinChange != lastSkinChange)
    {
        lastSkinChange = skinChange;
        applySkinColours();
    }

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
