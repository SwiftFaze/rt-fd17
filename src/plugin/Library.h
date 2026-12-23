#pragma once

#include "Parameters.h"

#include <vector>

namespace fd17
{

// What outlives a project: favourites and the theme. Every copy of the plugin shares it, so
// it's read from disk each time.
class Library
{
public:
    // With no folder given, uses the user's application data.
    explicit Library (juce::File folder = {});

    const std::vector<Patch>& favourites() const;
    bool isFavourite (const Patch&) const;
    void toggleFavourite (const Patch&);

    bool lightTheme() const;
    void setLightTheme (bool);

private:
    std::unique_ptr<juce::XmlElement> load (const juce::String& name) const;
    void save (const juce::String& name, const juce::XmlElement&) const;

    juce::File folder;
    mutable std::vector<Patch> cached; // as of the file's last change
    mutable juce::Time cachedAt;
};

} // namespace fd17
