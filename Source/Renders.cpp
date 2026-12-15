#include "Renders.h"

RenderStore::RenderStore (juce::File rootFolder) : root (std::move (rootFolder)) {}

int RenderStore::beginFile (const juce::String& name, const juce::String& group)
{
    auto safeName = juce::File::createLegalFileName (name.trim());
    if (safeName.isEmpty()) safeName = "render.wav";

    auto folder = root.getChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d"));
    const auto safeGroup = juce::File::createLegalFileName (group.trim());
    if (safeGroup.isNotEmpty()) folder = folder.getChildFile (safeGroup);
    if (! folder.createDirectory()) return -1;

    auto file = folder.getChildFile (safeName);
    if (file.exists()) file = file.getNonexistentSibling (true);

    Upload u;
    u.file = file;
    u.group = safeGroup;
    u.out = std::make_unique<juce::FileOutputStream> (file);
    if (u.out->failedToOpen()) return -1;

    const int id = nextId++;
    uploads[id] = std::move (u);
    return id;
}

bool RenderStore::appendBase64 (int id, const juce::String& base64)
{
    auto it = uploads.find (id);
    if (it == uploads.end()) return false;
    juce::MemoryOutputStream decoded;
    if (! juce::Base64::convertFromBase64 (decoded, base64)) return false;
    return it->second.out->write (decoded.getData(), decoded.getDataSize());
}

juce::var RenderStore::endFile (int id)
{
    auto* result = new juce::DynamicObject();
    const bool abort = id < 0;
    auto it = uploads.find (abort ? -id : id);
    if (it == uploads.end()) { result->setProperty ("error", "unknown upload"); return juce::var (result); }

    auto file = it->second.file;
    const auto group = it->second.group;
    it->second.out->flush();
    it->second.out.reset();
    uploads.erase (it);

    if (abort) { file.deleteFile(); result->setProperty ("error", "aborted"); return juce::var (result); }

    if (file.hasFileExtension ("zip")) unpackZip (file);
    else                                addFile (file, group);

    sendChangeMessage();
    result->setProperty ("path", file.getFullPathName());
    return juce::var (result);
}

void RenderStore::addFile (const juce::File& f, const juce::String& group)
{
    Item it;
    it.label = f.getFileName();
    it.paths.add (f.getFullPathName());
    items.insert (0, it);

    if (group.isNotEmpty() && group != "Drags")
        addToGroup (group, f);

    while (items.size() > maxItems) items.removeLast();
}

void RenderStore::addToGroup (const juce::String& label, const juce::File& f)
{
    for (auto& g : items)
        if (g.isGroup && g.label == label)
        {
            g.paths.addIfNotAlreadyThere (f.getFullPathName());
            return;
        }

    Item g;
    g.label = label;
    g.isGroup = true;
    g.paths.add (f.getFullPathName());
    items.insert (0, g);
}

void RenderStore::unpackZip (const juce::File& zipFile)
{
    // Kits (ChopShop) and MIDI packs (ChordLab) come as zips: unpack and offer each folder as a group.
    auto dest = zipFile.getSiblingFile (zipFile.getFileNameWithoutExtension());
    if (dest.exists()) dest = dest.getNonexistentSibling (true);
    juce::ZipFile zip (zipFile);
    if (zip.getNumEntries() == 0 || zip.uncompressTo (dest, true).failed())
    {
        addFile (zipFile, {});
        return;
    }

    std::map<juce::String, juce::Array<juce::File>> byFolder;
    for (const auto& f : dest.findChildFiles (juce::File::findFiles, true, "*"))
    {
        if (! (f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;mid;midi;sfz"))) continue;
        const auto rel = f.getParentDirectory().getRelativePathFrom (dest);
        byFolder[rel == "." ? juce::String() : rel].add (f);
    }

    const auto base = zipFile.getFileNameWithoutExtension();
    for (auto& [rel, files] : byFolder)
    {
        juce::Array<juce::File> audio, midi;
        for (auto& f : files) (f.hasFileExtension ("mid;midi") ? midi : audio).add (f);

        const auto label = base + (rel.isNotEmpty() ? " / " + rel.replaceCharacter ('\\', '/') : juce::String());
        if (audio.size() == 1) addFile (audio.getFirst(), {});
        else if (! audio.isEmpty())
        {
            Item g; g.isGroup = true; g.label = label + " (" + juce::String (audio.size()) + ")";
            for (auto& f : audio) g.paths.add (f.getFullPathName());
            items.insert (0, g);
        }
        for (auto& m : midi) addFile (m, {});
    }

    if (byFolder.empty()) addFile (zipFile, {});
    while (items.size() > maxItems) items.removeLast();
}

void RenderStore::clear()
{
    items.clear();
    sendChangeMessage();
}

juce::ValueTree RenderStore::toValueTree() const
{
    juce::ValueTree t ("renders");
    for (auto& it : items)
    {
        juce::ValueTree c ("item");
        c.setProperty ("label", it.label, nullptr);
        c.setProperty ("group", it.isGroup, nullptr);
        c.setProperty ("paths", it.paths.joinIntoString ("\n"), nullptr);
        t.appendChild (c, nullptr);
    }
    return t;
}

void RenderStore::fromValueTree (const juce::ValueTree& t)
{
    items.clear();
    for (auto c : t)
    {
        Item it;
        it.label = c.getProperty ("label").toString();
        it.isGroup = (bool) c.getProperty ("group");
        for (auto& p : juce::StringArray::fromLines (c.getProperty ("paths").toString()))
            if (p.isNotEmpty() && juce::File (p).existsAsFile()) it.paths.add (p);
        if (! it.paths.isEmpty()) items.add (it);
    }
    sendChangeMessage();
}
