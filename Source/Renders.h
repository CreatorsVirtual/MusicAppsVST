#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

/** Files the app exported (mixes, stems, chops, kits, MIDI). They are written to
    %LOCALAPPDATA%\MusicAppsVST\<app>\Renders and listed in the editor's Renders bar,
    where each item can be dragged onto a Studio One track. Message thread only. */
class RenderStore : public juce::ChangeBroadcaster
{
public:
    struct Item
    {
        juce::String label;
        juce::StringArray paths;
        bool isGroup = false;
    };

    explicit RenderStore (juce::File rootFolder);

    int beginFile (const juce::String& name, const juce::String& group);
    bool appendBase64 (int id, const juce::String& base64);
    juce::var endFile (int id);              // {path} / {error}; negative id aborts

    const juce::Array<Item>& getItems() const noexcept   { return items; }
    void clear();
    juce::File getRoot() const                            { return root; }
    bool isInside (const juce::File& f) const             { return f.isAChildOf (root); }

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

private:
    struct Upload
    {
        juce::File file;
        juce::String group;
        std::unique_ptr<juce::FileOutputStream> out;
    };

    void addFile (const juce::File&, const juce::String& group);
    void addToGroup (const juce::String& label, const juce::File&);
    void unpackZip (const juce::File&);

    juce::File root;
    std::map<int, Upload> uploads;
    int nextId = 1;
    juce::Array<Item> items;
    static constexpr int maxItems = 60;
};
