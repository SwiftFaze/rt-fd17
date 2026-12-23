#include "Editor.h"

namespace fd17
{

void Editor::DragTile::paint (juce::Graphics& g)
{
    g.setColour (juce::Colours::white);
    g.drawRect (getLocalBounds());
    g.drawText ("Drag a one-bar MIDI clip", getLocalBounds(), juce::Justification::centred);
}

void Editor::DragTile::mouseDrag (const juce::MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 4)
        return;
    started = true;
    if (const auto file = writeTestClip(); file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

Editor::Editor (Processor& p)
    : AudioProcessorEditor (p), processor (p),
      runAttachment (p.state, "run", run), alternateAttachment (p.state, "alternate", alternate)
{
    status.setJustificationType (juce::Justification::topLeft);
    for (auto* c : std::initializer_list<juce::Component*> { &run, &alternate, &status, &tile })
        addAndMakeVisible (c);
    setSize (420, 250);
    timerCallback();
    startTimerHz (20);
}

void Editor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0c0c12));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f));
    g.drawText ("RT-FD17 routing test", 16, 12, getWidth() - 32, 28, juce::Justification::left);
}

void Editor::resized()
{
    auto area = getLocalBounds().reduced (16).withTrimmedTop (32);
    run.setBounds (area.removeFromTop (28));
    alternate.setBounds (area.removeFromTop (28));
    status.setBounds (area.removeFromTop (64));
    tile.setBounds (area.removeFromBottom (52));
}

void Editor::timerCallback()
{
    const auto note = processor.lastNote.load();
    status.setText ("Song: " + juce::String (processor.songPlaying ? "playing" : "stopped")
                        + "   Beat: " + juce::String (processor.beat.load(), 2)
                        + "\nLast note in: " + (note < 0 ? juce::String ("none") : juce::MidiMessage::getMidiNoteName (note, true, true, 3)),
                    juce::dontSendNotification);
}

} // namespace fd17
