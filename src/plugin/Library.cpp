#include "Library.h"

namespace fd17
{

namespace
{
constexpr auto favouritesFile = "Favourites.xml", settingsFile = "Settings.xml";
}

Library::Library (juce::File folderToUse)
    : folder (folderToUse != juce::File {} ? folderToUse
                                           : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                                 .getChildFile ("RAWT").getChildFile ("RT-FD17"))
{
}

std::unique_ptr<juce::XmlElement> Library::load (const juce::String& name) const
{
    if (auto xml = juce::parseXML (folder.getChildFile (name)))
        return xml;
    return std::make_unique<juce::XmlElement> ("RtFd17");
}

void Library::save (const juce::String& name, const juce::XmlElement& xml) const
{
    folder.createDirectory();
    xml.writeTo (folder.getChildFile (name));
    cachedAt = {}; // file times are too coarse to spot our own quick edits
}

const std::vector<Sound>& Library::favourites() const
{
    const auto changed = folder.getChildFile (favouritesFile).getLastModificationTime();
    if (changed != cachedAt)
    {
        cachedAt = changed;
        cached.clear();
        const auto file = load (favouritesFile);
        for (const auto* xml : file->getChildWithTagNameIterator ("Patch"))
            cached.push_back (soundFromXml (*xml));
    }
    return cached;
}

bool Library::isFavourite (const Sound& sound) const
{
    const auto& all = favourites();
    return std::find (all.begin(), all.end(), sound) != all.end();
}

void Library::toggleFavourite (const Sound& sound)
{
    const auto file = load (favouritesFile);
    for (auto* xml : file->getChildWithTagNameIterator ("Patch"))
        if (soundFromXml (*xml) == sound)
        {
            file->removeChildElement (xml, true);
            save (favouritesFile, *file);
            return;
        }
    file->addChildElement (toXml (sound).release());
    save (favouritesFile, *file);
}

bool Library::lightTheme() const { return load (settingsFile)->getBoolAttribute ("light"); }

void Library::setLightTheme (bool light)
{
    const auto file = load (settingsFile);
    file->setAttribute ("light", light);
    save (settingsFile, *file);
}

float Library::railOpacity() const { return juce::jlimit (0.0f, 1.0f, (float) load (settingsFile)->getDoubleAttribute ("railOpacity", 1.0)); }

void Library::setRailOpacity (float opacity)
{
    const auto file = load (settingsFile);
    file->setAttribute ("railOpacity", opacity);
    save (settingsFile, *file);
}

RollSettings Library::rollSettings() const { return rollSettingsFromXml (load (settingsFile)->getChildByName ("Random")); }

void Library::setRollSettings (const RollSettings& settings)
{
    const auto file = load (settingsFile);
    file->deleteAllChildElementsWithTagName ("Random");
    file->addChildElement (toXml (settings).release());
    save (settingsFile, *file);
}

} // namespace fd17
