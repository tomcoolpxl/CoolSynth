#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <juce_core/juce_core.h>

namespace coolsynth::plugin
{
    // Snapshot-based undo for the parameter surface. Each entry is the complete set of
    // normalised parameter values plus the patch identity that was current before an
    // edit, so undo restores the exact pre-edit state regardless of how many
    // parameters the edit touched. Message thread only.
    class ParameterUndoHistory final
    {
    public:
        struct Snapshot
        {
            juce::String label;
            std::vector<float> normalisedValues;
            juce::String patchName;
            bool patchDirty = false;
            juce::String sound; // what the processor keeps beside the values: each layer's sound and the macros' names (D380)
            juce::String controllers; // a learn's or a Remove's step: the controller's whole mapping, as JSON; empty for any other step
            std::array<std::uint32_t, 2> soundNumbers {}; // which load each layer's sound came from (NewSoundScope, D719)
        };

        static constexpr int maximumDepth = 200;

        // Opens an edit: the snapshot is parked until commitEdit() confirms a change.
        void beginEdit(Snapshot before)
        {
            pendingEdit = std::move(before);
            editPending = true;
        }

        bool isEditPending() const noexcept { return editPending; }

        // Closes the edit opened by beginEdit(). The snapshot is kept only when the
        // values actually changed, so a click without a drag leaves no undo step.
        // `otherChange`: something kept beside the values changed (a slot's own file,
        // WP10 chunk 11), so the step is kept with the values the same.
        // True when it was kept.
        bool commitEdit(const std::vector<float>& valuesAfterEdit, bool otherChange = false)
        {
            if (! editPending)
                return false;

            editPending = false;

            if (! otherChange && pendingEdit.normalisedValues == valuesAfterEdit)
                return false;

            undoStack.push_back(std::move(pendingEdit));
            redoStack.clear();
            ++changes;

            if (static_cast<int>(undoStack.size()) > maximumDepth)
                undoStack.erase(undoStack.begin());
            return true;
        }

        // Opens the newest step again as the pending edit, its snapshot from before kept: what is
        // committed next joins it (a run of nudges, D375). Nothing happens without a step.
        void reopenNewest()
        {
            if (! canUndo())
                return;
            pendingEdit = std::move(undoStack.back());
            undoStack.pop_back();
            editPending = true;
            ++changes;
        }

        // Rises whenever a step is made, reopened, undone, redone or cleared.
        std::uint32_t revision() const noexcept { return changes; }

        bool canUndo() const noexcept { return ! undoStack.empty(); }
        bool canRedo() const noexcept { return ! redoStack.empty(); }

        /** The step an undo or a redo gives back is a learn's or a Remove's: the controller's mapping goes back with it. */
        bool undoHasControllers() const noexcept { return canUndo() && undoStack.back().controllers.isNotEmpty(); }
        bool redoHasControllers() const noexcept { return canRedo() && redoStack.back().controllers.isNotEmpty(); }

        juce::String getUndoLabel() const { return canUndo() ? undoStack.back().label : juce::String {}; }
        juce::String getRedoLabel() const { return canRedo() ? redoStack.back().label : juce::String {}; }

        // Pops the newest undo entry; `current` is pushed to the redo stack under the
        // same label so redo restores what undo just replaced.
        Snapshot popUndo(Snapshot current)
        {
            jassert(canUndo());
            auto restored = std::move(undoStack.back());
            undoStack.pop_back();
            current.label = restored.label;
            redoStack.push_back(std::move(current));
            ++changes;
            return restored;
        }

        Snapshot popRedo(Snapshot current)
        {
            jassert(canRedo());
            auto restored = std::move(redoStack.back());
            redoStack.pop_back();
            current.label = restored.label;
            undoStack.push_back(std::move(current));
            ++changes;
            return restored;
        }

        void clear()
        {
            undoStack.clear();
            redoStack.clear();
            editPending = false;
            ++changes;
        }

    private:
        std::vector<Snapshot> undoStack;
        std::vector<Snapshot> redoStack;
        Snapshot pendingEdit;
        bool editPending = false;
        std::uint32_t changes = 0;
    };
}
