#pragma once

#include "Parameters.h"

#include <vector>

namespace fd17
{

// What outlives a project: favourites, the theme, the field's opacity and how Random was last set. Every copy of the plugin shares it, so
// it's read from disk each time.
class Library
{
public:
    // With no folder given, uses the user's application data.
    explicit Library (juce::File folder = {});

    const std::vector<Sound>& favourites() const;
    bool isFavourite (const Sound&) const;
    void toggleFavourite (const Sound&);

    bool lightTheme() const;
    void setLightTheme (bool);
    float railOpacity() const; // how strong the field's box and rails are drawn, 0 to 1
    void setRailOpacity (float);
    RollSettings rollSettings() const; // for a new copy of the plugin
    void setRollSettings (const RollSettings&);

private:
    std::unique_ptr<juce::XmlElement> load (const juce::String& name) const;
    void save (const juce::String& name, const juce::XmlElement&) const;

    juce::File folder;
    mutable std::vector<Sound> cached; // as of the file's last change
    mutable juce::Time cachedAt;
};

} // namespace fd17
