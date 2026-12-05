// SONOVEIL — saving a user preset from the UI: asks before another preset would be replaced.
// A sound saved again under its own name is saved without a question, as before. A name that belongs
// to another preset (or to this sound's preset after another instance changed it) is replaced only
// after the user says so, and only if the preset is still the version the question was about.
#pragma once

#include "PluginProcessor.h"

#include <cheebow/audio/ui/Popups.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
// save (expectedRevision): the actual save; returns an error or empty.
// done (error, cancelled): after the save, or after the user chose not to replace.
// The question belongs to `dialogs` (the asking component's): it is drawn in the editor's theme and closes, unanswered,
// with that component (the editor closed: nothing is saved, done is not called).
void saveWithOverwriteCheck (cheebow::audio::ui::DialogOwner& dialogs, SonoveilAudioProcessor& proc, const juce::String& name, sonoveil::presets::Kind kind,
                             std::function<juce::String (const juce::String* expectedRevision)> save,
                             std::function<void (const juce::String& error, bool cancelled)> done);
// The question's wording (tests).
juce::String overwriteQuestion (const SonoveilAudioProcessor::SaveTarget& target);
} // namespace ui
