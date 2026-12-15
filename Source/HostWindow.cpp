#include "HostWindow.h"
#include "PluginProcessor.h"

#if JUCE_WINDOWS
 #include "Win32Dock.h"
#endif

//==============================================================================
bool AppBrowser::pageAboutToLoad (const juce::String& url)
{
    if (url.startsWithIgnoreCase (allowedPrefix)
        || url.startsWithIgnoreCase ("about:")
        || url.startsWithIgnoreCase ("data:")
        || url.startsWithIgnoreCase ("blob:")
        || url.startsWith (juce::WebBrowserComponent::getResourceProviderRoot()))
        return true;

    // Anything else (help links, the MPC web UI "open in tab") goes to the normal browser.
    if (url.startsWithIgnoreCase ("http:") || url.startsWithIgnoreCase ("https:"))
        juce::URL (url).launchInDefaultBrowser();
    return false;
}

void AppBrowser::newWindowAttemptingToLoad (const juce::String& url)
{
    if (url.startsWithIgnoreCase ("http:") || url.startsWithIgnoreCase ("https:"))
        juce::URL (url).launchInDefaultBrowser();
}

//==============================================================================
HostWindow::HostWindow (WebAppProcessor& p) : processor (p)
{
    setOpaque (true);
    setSize (processor.editorWidth, juce::jmax (200, processor.editorHeight - 30));

   #if JUCE_WINDOWS
    addToDesktop (0);   // borderless, not on the taskbar (JUCE gives it WS_EX_TOOLWINDOW)
    setTopLeftPosition (parkX, parkY);
    setVisible (true);
    if (auto* peer = getPeer())
        ma::win32::prepareParkedWindow (peer->getNativeHandle());
   #endif
}

HostWindow::~HostWindow()
{
    undock();
    browser.reset();
}

void HostWindow::createBrowser()
{
    browser.reset();

    const auto pageUrl = processor.getAppPageUrl();
    const juce::String allowed ("file:");   // the app is a local file; WebView2 URL-encodes paths its own way

    auto& proc = processor;
    auto options = juce::WebBrowserComponent::Options {}
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withNativeIntegrationEnabled()
        .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2 {}
                                     .withUserDataFolder (processor.getWebViewProfileFolder())
                                     .withStatusBarDisabled()
                                     .withBackgroundColour (juce::Colour (0xff121212)))
        .withEventListener ("ma_midi",  [&proc] (const juce::var& v) { proc.onAppMidi (v); })
        .withEventListener ("ma_clear", [&proc] (const juce::var&)   { proc.onAppClear(); })
        .withEventListener ("ma_ready", [&proc] (const juce::var&)   { proc.onAppReady(); })
        .withEventListener ("ma_state", [&proc] (const juce::var& v) { proc.onAppState (v["json"].toString(), (int) v["gen"]); })
        .withUserScript (processor.getBridgeScript());
    options = processor.addNativeFunctions (options);

    browser = std::make_unique<AppBrowser> (options, allowed);
    addAndMakeVisible (*browser);
    resized();
    browser->goToURL (pageUrl.toString (false));
}

void HostWindow::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff121212));
}

void HostWindow::resized()
{
    if (browser != nullptr)
        browser->setBounds (getLocalBounds());
}

//==============================================================================
juce::Rectangle<int> HostWindow::physicalAreaFor (juce::Component& area) const
{
    if (auto* peer = area.getPeer())
    {
        const auto logical = peer->getAreaCoveredBy (area);
        return (logical.toDouble() * peer->getPlatformScaleFactor()).toNearestInt();
    }
    return {};
}

void HostWindow::dockInto (juce::Component& area)
{
    dockArea = &area;

   #if JUCE_WINDOWS
    auto* areaPeer = area.getPeer();
    auto* ownPeer = getPeer();
    if (areaPeer == nullptr || ownPeer == nullptr) return;

    const auto r = physicalAreaFor (area);
    dockedParent = areaPeer->getNativeHandle();
    ma::win32::dock (ownPeer->getNativeHandle(), dockedParent, r.getX(), r.getY(), r.getWidth(), r.getHeight());
    docked = true;
   #else
    // Other platforms (build checks only): plain child component; the page reloads when the editor closes.
    area.addAndMakeVisible (*this);
    setBounds (area.getLocalBounds());
    docked = true;
   #endif
}

void HostWindow::updateDock (juce::Component& area)
{
    if (! docked) return;

   #if JUCE_WINDOWS
    auto* ownPeer = getPeer();
    if (ownPeer == nullptr) return;

    // The host destroyed or replaced the editor window (the WM_DESTROY guard already parked us).
    if (! ma::win32::isWindow (dockedParent) || ma::win32::getParent (ownPeer->getNativeHandle()) != dockedParent)
    {
        docked = false;
        dockedParent = nullptr;
        return;
    }

    const auto r = physicalAreaFor (area);
    if (! r.isEmpty())
        ma::win32::setChildBounds (ownPeer->getNativeHandle(), r.getX(), r.getY(), r.getWidth(), r.getHeight());
   #else
    setBounds (area.getLocalBounds());
   #endif
}

void HostWindow::undock()
{
    if (! docked) return;
    docked = false;

   #if JUCE_WINDOWS
    if (auto* ownPeer = getPeer())
    {
        const auto scale = ownPeer->getPlatformScaleFactor();
        ma::win32::undock (ownPeer->getNativeHandle(), parkX, parkY,
                           juce::roundToInt (getWidth() * scale), juce::roundToInt (getHeight() * scale));
    }
    dockedParent = nullptr;
   #else
    if (auto* parent = getParentComponent())
        parent->removeChildComponent (this);
   #endif
    dockArea = nullptr;
}

