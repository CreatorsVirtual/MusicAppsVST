#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

class WebAppProcessor;

/** WebBrowserComponent that keeps the app page in place: external links open in the system browser. */
class AppBrowser : public juce::WebBrowserComponent
{
public:
    AppBrowser (const Options& o, juce::String allowedPrefixIn)
        : juce::WebBrowserComponent (o), allowedPrefix (std::move (allowedPrefixIn)) {}

    bool pageAboutToLoad (const juce::String& url) override;
    void newWindowAttemptingToLoad (const juce::String& url) override;

private:
    juce::String allowedPrefix;
};

/** Persistent window that owns the app page for the lifetime of the plugin instance.
    While the editor is open it is docked inside it; while closed it is parked off-screen,
    so sequencers, MIDI and autosave keep running. */
class HostWindow : public juce::Component
{
public:
    explicit HostWindow (WebAppProcessor&);
    ~HostWindow() override;

    void createBrowser();                       // (re)creates the page with the processor's current state
    AppBrowser* getBrowser() noexcept           { return browser.get(); }

    void dockInto (juce::Component& area);
    void updateDock (juce::Component& area);
    void undock();
    bool isDocked() const noexcept              { return docked; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Rectangle<int> physicalAreaFor (juce::Component& area) const;

    WebAppProcessor& processor;
    std::unique_ptr<AppBrowser> browser;
    bool docked = false;
    void* dockedParent = nullptr;
    juce::Component::SafePointer<juce::Component> dockArea;

    static constexpr int parkX = -20000, parkY = -20000;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostWindow)
};
