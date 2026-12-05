#include "UI/SavePrompt.h"

namespace ui
{
juce::String overwriteQuestion (const SonoveilAudioProcessor::SaveTarget& target)
{
    if (target.fromProject)
        return "This sound came with the project. The preset \"" + target.name + "\" in your preset folder may have been changed since the project was saved. Replace it with the current sound?";
    return target.changedElsewhere ? "\"" + target.name + "\" was changed in another SONOVEIL since this one loaded it. Replace it with the current sound?"
                                   : "A preset named \"" + target.name + "\" already exists. Replace it?";
}

void saveWithOverwriteCheck (cheebow::audio::ui::DialogOwner& dialogs, SonoveilAudioProcessor& proc, const juce::String& name, sonoveil::presets::Kind kind,
                             std::function<juce::String (const juce::String* expectedRevision)> save,
                             std::function<void (const juce::String& error, bool cancelled)> done)
{
    const auto target = proc.userSaveTarget (name, kind);
    if (! target.needsConfirmation)
    {
        done (save (&target.revision), false); // nothing there, or the current sound saved again: if that changed in between, the save says so
        return;
    }
    // the callers' `save` and `done` hold safe pointers to their components; the answer is dropped when the asking component
    // has gone (DialogOwner), so nothing here touches `proc` after the editor closed
    dialogs.confirm ("Replace Preset", overwriteQuestion (target), "Replace", "Cancel",
        [doSave = std::move (save), finished = std::move (done), revision = target.revision] (bool replace) {
            if (! replace) { finished ({}, true); return; }
            finished (doSave (&revision), false);
        }, juce::MessageBoxIconType::NoIcon);
}
} // namespace ui
