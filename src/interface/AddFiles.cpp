#include "interface/AddFiles.h"

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/OwnFiles.h"

namespace coolsynth::ui::addFiles
{
    void choose(std::function<void(const juce::StringArray& added, const juce::String& said)> done)
    {
        static juce::File lastFolder;                    // the folder it last opened in this run; the system's own choice the first time
        static std::unique_ptr<juce::FileChooser> open; // one at a time; a second click replaces it
        open = std::make_unique<juce::FileChooser>("Add files to your files", lastFolder, "*.wav;*.aif;*.aiff;*.flac", true);
        open->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [done = std::move(done)](const juce::FileChooser& chooser)
                          {
                              juce::StringArray paths;
                              for (const auto& f : chooser.getResults())
                                  paths.add(f.getFullPathName());
                              if (paths.isEmpty())
                                  return; // Cancel adds nothing
                              lastFolder = chooser.getResult().getParentDirectory();
                              juce::String said;
                              const auto added = coolsynth::samples::own::add(paths, said);
                              if (done)
                                  done(added, said);
                          });
    }
}
