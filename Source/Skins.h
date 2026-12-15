#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ma
{
/** Shared skins (Source/skins.json). The chosen skin is global: it lives in
    %LOCALAPPDATA%\MusicAppsVST\settings.json, so every plugin (and ToneVocal) follows it. */
class Skins
{
public:
    static Skins& get();

    void loadDefinitions (const juce::String& jsonText);      // call once with the embedded skins.json
    bool isLoaded() const noexcept                            { return skins.isArray(); }

    juce::StringArray getIds() const;
    juce::StringArray getNames() const;

    juce::String getCurrentId();                               // re-reads settings.json when it changed
    void setCurrentId (const juce::String& id);
    int getChangeCount();                                      // increments whenever the skin changes

    juce::var getSkin (const juce::String& id) const;          // object with palette keys, or void
    juce::var getAppMap (const juce::String& appId) const;     // css var -> palette key

    /** Palette colour of the current skin, or fallback for "original". */
    juce::Colour colour (const juce::String& key, juce::Colour fallback);

    static juce::File getSettingsFile();

private:
    Skins() = default;
    void refreshFromDisk();

    juce::var skins, apps;
    juce::String currentId { "original" };
    juce::Time lastFileTime;
    juce::int64 lastCheckMs = 0;
    int changeCount = 0;
    juce::CriticalSection lock;
};
} // namespace ma
