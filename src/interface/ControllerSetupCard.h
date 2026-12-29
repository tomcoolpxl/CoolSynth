#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <juce_core/juce_core.h>

#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"

class SynthAudioProcessor;

namespace coolsynth::ui
{
    class InterfaceModel;
}

/*
    The MIDI controller setup card's own words and doings, served to the web page's box (src/screen/LinkBridge.cpp,
    docs/design/screen.md "MIDI controller setup"): the rows and their words, the ready setups and the one in use,
    Load, Remove all mappings, the learned controls' lines and their removal, and the guided setup's steps (their
    words, what a heard control does, Back, Skip, Done, Cancel, the pause after a control and the wait while another
    window learns). The page draws it. Message thread.
*/
namespace coolsynth::ui::controllerCard
{
    /** The words of the card's head, buttons and list. */
    struct Words
    {
        juce::String title, guidedTitle, choose, noneChosen, load, start, on, off, resetAll, remove, cancel, back, skip, done,
            learnedTitle, learnedNone, removeAllLearned, learn, controllerColumn, movesColumn, rangeColumn, listening,
            lowest, highest; // a learned row's range ends
    };
    [[nodiscard]] const Words& words();

    /** A row of the two columns: its key (status, presets, guided, driver, reset), its name, its words, its column. */
    struct Row
    {
        juce::String key, label, says;
        int column = 0;
    };
    /** The rows as they show: `chosen` the ready setup the list shows (-1 none), `confirmingReset` Reset asking first. */
    [[nodiscard]] std::vector<Row> rows(const InterfaceModel&, int chosen, bool confirmingReset);
    /** Status's words: who is set up, the MiniLab on its driver, that the setup is the computer's. */
    [[nodiscard]] juce::String statusWords(const InterfaceModel&);

    /** The ready setup in use, by its place in midi::readyProfiles(), -1 none. */
    [[nodiscard]] int presetInUse();
    /** Load: ready setup `index` becomes this computer's mapping. False for none. */
    bool loadPreset(int index);
    /** Reset's Remove: every mapping on this computer gone. */
    void removeEverything();

    /** Where the learned controls' words are read: on the panel, or on the web page (its controls, MIDI learn). */
    enum class Surface { panel, page };
    /** The learned list's words while it is empty. */
    [[nodiscard]] juce::String learnedEmptyWords(Surface);
    /** Remove all…'s question for `count` learned controls. */
    [[nodiscard]] juce::String removeAllLearnedWords(int count);

    /** A learned control as its row shows it: its setting, the controller ("CC 74 ch 1"), what it moves ("A · Ladder ·
        Cutoff"), its range 0 to 1 at both ends. */
    struct Learned
    {
        juce::String id, control, moves;
        float low = 0.0f, high = 1.0f;
    };
    [[nodiscard]] std::vector<Learned> learnedLines(const InterfaceModel&);
    /** A range end as the setting writes it ("12.0 kHz"), or a share. */
    [[nodiscard]] juce::String rangeText(SynthAudioProcessor&, const juce::String& id, float value);
    /** A range end typed in the setting's words ("2.5 kHz"), read as the setting's typing box reads it, 0 to 1; a
        share ("40 %") for a setting not found; `fallback` for words with no number there. */
    [[nodiscard]] float rangeValue(SynthAudioProcessor&, const juce::String& id, const juce::String& text, float fallback);
    /** A change of the mapping as one undo step (0.9.3), named `label`. */
    void editMap(SynthAudioProcessor&, const juce::String& label, coolsynth::midi::ControllerMap changed);
    /** A learned row's ×, one undo step; `moves` names it. */
    void removeLearned(SynthAudioProcessor&, const juce::String& id, const juce::String& moves);
    /** Remove all… for the learned ones only (D669): the guided setup's stay. False with none. */
    bool removeAllLearned(SynthAudioProcessor&);
    /** A learned row's range, one undo step; false when it did not change. */
    bool setRange(SynthAudioProcessor&, const juce::String& id, const juce::String& moves, float low, float high);

    /** A control as WP11 writes it: "CC 74 ch 1". */
    [[nodiscard]] juce::String shortControl(const coolsynth::midi::ControlId&);
    /** A learn's progress in the card's words (ControllerSetup's own, read by their fixed starts). */
    [[nodiscard]] juce::String progressWords(const juce::String& progress);

    /** The guided setup's places in order: Knob 1 to 8, the browse knob, its press, the Page button, the four faders
        (Layer A, Layer B, FX Mix, Volume), Shift, Back. */
    [[nodiscard]] std::vector<coolsynth::midi::Place> guidedSteps();
    /** A step's place and what to do, as the card letters them. */
    [[nodiscard]] juce::StringArray guidedStepLines(coolsynth::midi::Place);

    /** The guided setup on one synth (D211, its steps D404, D411, K14): a step listens for its control; a control heard
        is saved at once and the next step follows after a moment; a button where a knob is asked is refused, but for the
        browse knob, where two buttons step left and right. Cancel puts back the setup as it was at Start. */
    class GuidedSetup final
    {
    public:
        explicit GuidedSetup(SynthAudioProcessor&);
        ~GuidedSetup();

        std::function<void()> onStep;   // a new step: its words, Back's state
        std::function<void()> onHeard;  // what was heard changed
        std::function<void()> onEnd;    // ended by Done, Cancel or past the last step

        void start();
        void back() { goTo(step - 1); }
        void skip() { goTo(step + 1); }
        /** Done, Escape: the mappings heard stay. */
        void done();
        /** Cancel: the setup put back as it was at Start. */
        void cancel();
        /** Stopped with no word (the card hidden or opened again). */
        void stop();
        /** About ten times a second: the next step after a heard control's pause; another window's learn waited for. */
        void tick();
        /** As a learn's progress would say it (tests without a controller). */
        void hear(const juce::String& progress) { setHeard(progressWords(progress)); }

        [[nodiscard]] bool active() const noexcept { return stepping; }
        [[nodiscard]] int at() const noexcept { return step; }
        [[nodiscard]] int count() const noexcept { return static_cast<int>(steps.size()); }
        [[nodiscard]] const juce::String& heard() const noexcept { return heardWords; }
        /** "Step 1 of 17", its place, what to do, "Current: …", what was heard or "Waiting for input…". */
        [[nodiscard]] juce::StringArray texts() const;

    private:
        void goTo(int next);
        void listen();
        void listenNoMore();
        void heardControl(coolsynth::midi::Place, const coolsynth::midi::ControllerSetup::Heard&);
        void setHeard(const juce::String&);

        SynthAudioProcessor& synth;
        std::vector<coolsynth::midi::Place> steps;
        coolsynth::midi::ControllerSetup::Kept before;
        juce::String heardWords;
        juce::uint32 advanceAt = 0;
        int step = 0, token = 0;
        bool stepping = false, listening = false, waitingForOther = false;
        std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    };
}
