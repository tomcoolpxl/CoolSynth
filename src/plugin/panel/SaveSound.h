#pragma once

#include <functional>
#include <memory>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

class SynthAudioProcessor;

/*
    Save sound (WP10 chunk 8; D417, D425, D427, D429, D442): a box over the dimmed window, 400 wide, in its middle, as
    Preferences is drawn (coolsynth-etched-questions-3.html ?q=9 way B, questions-7.html ?q=4 way A, questions-10.html
    ?q=6 way A): its head "Save sound" and its ×; "Sound name" and its well, the sound's name in it, selected; "Kind" and
    a menu 180 wide of the ten kinds, reading the sound's kind, or "No kind" until one is picked ("No kind" is no row of
    the menu); a rule, then "Save" and "Cancel" at the right. The dialogs' edge (D421).

    A name My Sounds already has goes as Rename does (D429): "Name already in use" under the field while it is typed,
    then Save asks `Replace "<name>"?` with Replace and Cancel in the foot's place; Replace moves the old sound to the
    Recycle Bin (the Trash on the Mac) and saves. It replaces the old `"<name>" already exists. Replace?` window.

    It closes on Save, Cancel, × and Escape; a click beside it does nothing (D425). Enter saves, or replaces in the
    Replace step. Its parts are in the board's map while it is open (D443): saveSound, saveSound.close, saveSound.name,
    saveSound.kind (its menu saveSound.kind.menu, rows by their words), saveSound.save, saveSound.cancel,
    saveSound.replace. Message thread.
*/
namespace coolsynth::panel
{
    class SaveSound final : public juce::Component
    {
    public:
        struct Actions
        {
            std::function<void(const juce::String&)> notice; // a line for the hint line (a save or a move that failed)
            std::function<void()> changed;                    // saved: the panel catches up (the list, the name)
            std::function<void()> takeKeys;                   // closed: the computer's keys back to the editor
        };

        SaveSound(Section::Context, SynthAudioProcessor&, UiMap&);
        ~SaveSound() override;

        Actions actions;

        /** Opens on the sound as it is: its name, selected, and its kind. */
        void show();
        /** Closes with nothing saved. */
        void hide();
        [[nodiscard]] bool showing() const noexcept { return isVisible(); }

        /** Save or Enter: saves, asks the Replace step for a name in use, or replaces in the step. */
        void pressSave();
        /** Cancel or Escape: back from the Replace step to the name, else closed. */
        void pressCancel();
        /** The Kind menu's pick. */
        void chooseKind(const juce::String& kind);
        /** As if typed into the name's well. */
        void typeName(const juce::String& name);

        /** Escape, Enter and Return while it shows (the editor hands them on when the field does not have them). */
        bool keyPressed(const juce::KeyPress&) override;

        /** The board's size changed: centred again. */
        void resized() override;
        void poll();
        /** The skin changed: its kept image made again. */
        void remake();
        [[nodiscard]] Section& plateSection() noexcept;

        void paint(juce::Graphics&) override;
        /** A dialog to a screen reader (WP12), "Save sound". */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return focus::dialogHandler(*this); }
        void mouseDown(const juce::MouseEvent&) override;

        // ---- For tests and the MCP ----
        [[nodiscard]] juce::String nameText() const;
        /** The kind as the menu reads it: a kind, or "No kind". */
        [[nodiscard]] juce::String kindShown() const;
        /** The name typed is another saved sound's: "Name already in use" shows. */
        [[nodiscard]] bool nameTaken() const;
        /** The Replace step shows. */
        [[nodiscard]] bool askingToReplace() const noexcept;
        [[nodiscard]] juce::Rectangle<float> plateArea() const; // in the board
        [[nodiscard]] juce::TextEditor& nameField() noexcept;
        /** What read_screen says of it. */
        [[nodiscard]] juce::String says() const;

        static constexpr float width = 400.0f;

        class Plate;
        class NameField;
        class KindDrop;

    private:
        void nameParts();
        void unnameParts();
        /** The Replace step shown for `name`. */
        void askToReplace(const juce::String& name);

        SynthAudioProcessor& synth;
        UiMap& map;
        std::unique_ptr<Plate> plate;
        std::unique_ptr<juce::Component> plateShadow; // 0.18.0: the menus' soft shadow behind the plate (FloatShadow.h), after it so it goes first
    };
}
