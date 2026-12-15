#include "Skins.h"

namespace ma
{
Skins& Skins::get()
{
    static Skins instance;
    return instance;
}

juce::File Skins::getSettingsFile()
{
   #if JUCE_WINDOWS
    const auto base = juce::File::getSpecialLocation (juce::File::windowsLocalAppData);
   #else
    const auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #endif
    return base.getChildFile ("MusicAppsVST").getChildFile ("settings.json");
}

void Skins::loadDefinitions (const juce::String& jsonText)
{
    const juce::ScopedLock sl (lock);
    if (skins.isArray()) return;
    const auto root = juce::JSON::parse (jsonText);
    skins = root["skins"];
    apps = root["apps"];
    refreshFromDisk();
}

void Skins::refreshFromDisk()
{
    const auto f = getSettingsFile();
    const auto t = f.getLastModificationTime();
    if (f.existsAsFile() && t == lastFileTime) return;
    lastFileTime = t;

    juce::String id ("original");
    if (f.existsAsFile())
    {
        const auto v = juce::JSON::parse (f);
        if (v["skin"].isString()) id = v["skin"].toString();
    }
    if (! getSkin (id).isObject()) id = "original";
    if (id != currentId) { currentId = id; ++changeCount; }
}

juce::String Skins::getCurrentId()
{
    const juce::ScopedLock sl (lock);
    const auto now = juce::Time::currentTimeMillis();
    if (now - lastCheckMs > 500) { lastCheckMs = now; refreshFromDisk(); }
    return currentId;
}

int Skins::getChangeCount()
{
    getCurrentId();
    const juce::ScopedLock sl (lock);
    return changeCount;
}

void Skins::setCurrentId (const juce::String& id)
{
    const juce::ScopedLock sl (lock);
    if (! getSkin (id).isObject() || id == currentId) return;

    auto f = getSettingsFile();
    f.getParentDirectory().createDirectory();
    juce::var settings = f.existsAsFile() ? juce::JSON::parse (f) : juce::var();
    if (! settings.isObject()) settings = juce::var (new juce::DynamicObject());
    settings.getDynamicObject()->setProperty ("skin", id);
    f.replaceWithText (juce::JSON::toString (settings, false));

    lastFileTime = f.getLastModificationTime();
    currentId = id;
    ++changeCount;
}

juce::StringArray Skins::getIds() const
{
    juce::StringArray out;
    if (auto* a = skins.getArray()) for (auto& s : *a) out.add (s["id"].toString());
    return out;
}

juce::StringArray Skins::getNames() const
{
    juce::StringArray out;
    if (auto* a = skins.getArray()) for (auto& s : *a) out.add (s["name"].toString());
    return out;
}

juce::var Skins::getSkin (const juce::String& id) const
{
    if (auto* a = skins.getArray())
        for (auto& s : *a)
            if (s["id"].toString() == id) return s;
    return {};
}

juce::var Skins::getAppMap (const juce::String& appId) const
{
    return apps[juce::Identifier (appId)];
}

juce::Colour Skins::colour (const juce::String& key, juce::Colour fallback)
{
    const auto s = getSkin (getCurrentId());
    const auto v = s[juce::Identifier (key)].toString();
    if (v.length() == 7 && v.startsWithChar ('#'))
        return juce::Colour ((juce::uint32) (0xff000000u | (juce::uint32) v.substring (1).getHexValue32()));
    return fallback;
}
} // namespace ma
