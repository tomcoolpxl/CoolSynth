#pragma once

#include <functional>
#include <utility>
#include <vector>

#include <juce_core/juce_core.h>

#include "interface/MenuSpec.h"

class SynthAudioProcessor;

namespace coolsynth::ui
{
    class InterfaceModel;
}

/*
    The sound browser's own logic, served to the web page's browser
    (src/screen/LinkBridge.cpp, docs/design/screen.md "The sound browser"): what it lists and in which order,
    the filters and the search, the layers' marks, the nothing-new rule of a click, the audition, the list's keys, the
    row menu, the stars and Save sound's save and replace. The page draws it. Message thread only.
*/
namespace coolsynth::ui::catalog
{
    /** A sound as the browser lists it: a factory sound by its bank index, a saved one by InterfaceModel's id (from
        mySoundBase). */
    struct Sound
    {
        int id = -1;
        juce::String name, room, kind;
        juce::StringArray pills; // the engines, "A+B" first for a sound of both layers
        juce::File file;         // a saved sound's
        std::vector<std::pair<int, int>> instruments; // a saved sound's library instruments, read with its file (TODO 60)

        [[nodiscard]] bool mine() const { return file != juce::File(); }
        [[nodiscard]] juce::String ratingKey() const;
    };

    /** The factory's sounds in the order shown, the Atelier's first (D469), made once. */
    [[nodiscard]] const std::vector<Sound>& factorySounds();
    /** The bank's rooms in the order shown. */
    [[nodiscard]] juce::StringArray factoryRooms();
    /** Made with: the engines as the pills name them, and "Filter" for a filter ringing on its own (Siren). */
    [[nodiscard]] const juce::StringArray& madeWithNames();

    /** The library instrument a sound plays that is not installed, empty when all are (WP14: greyed). Reads the disk. */
    [[nodiscard]] juce::String missingOf(const Sound&);
    /** What a greyed sound's hint tells the player to do (WP14, D565). */
    [[nodiscard]] juce::String installHowWords();

    /** Which list: the factory's or the player's own. */
    enum class Tab { sounds, mine };

    /** A filter list (a column of the browser): its key, its head, its "All" row, its rows; Room only on Sounds. */
    struct FilterList
    {
        juce::String key, name, all;
        juce::StringArray values;
        bool soundsOnly = false;
    };
    /** Room, Kind and Made with, in that order. */
    [[nodiscard]] const std::vector<FilterList>& filterLists();

    /** What the browser shows: its tab, a chosen row of each filter list by its key (empty: "All"), the search. */
    struct Filter
    {
        Tab tab = Tab::sounds;
        juce::String room, kind, made, search;

        [[nodiscard]] juce::String chosen(const juce::String& key) const;
        /** False for a key that is no filter list's. */
        bool choose(const juce::String& key, const juce::String& value);
    };
    /** Whether a sound is listed: the tab's filters and the search by its name. */
    [[nodiscard]] bool passes(const Sound&, const Filter&);

    /** A click on star `clicked` (1 to 5): those stars, or none on the stars it has (D412, D415). The stars it has after. */
    int rate(const juce::String& ratingKey, int clicked);

    /** An audition (D390): the sound in work kept once, `sound` loaded as a click would load it (whole, or into Load
        into's layer) with no undo step left behind, the phrase of `kind`. */
    void startAudition(SynthAudioProcessor&, int sound, const juce::String& kind);

    /** My sounds empty: the folder in the computer's file window. */
    void showMySoundsFolder();

    /** The list's step from row `now` (-1: none) by `step` rows in a list of `count`, clamped; from none, the first
        going down and the last going up. -1 for an empty list. */
    [[nodiscard]] int stepRow(int now, int step, int count);

    /** Typing to jump in a list (WP12, the APG's listbox): letters typed within 500 ms make one search. */
    struct TypeAhead
    {
        juce::String typed;
        juce::uint32 at = 0;

        /** The words to look for after character `c`, or empty when it is none (a control key, a key with Ctrl or Alt). */
        juce::String add(juce::juce_wchar c, bool modified);
        /** The next of `count` rows from `from` (wrapping, `from` itself last unless the search grew) whose words start
            with what was typed; -1 for none. */
        [[nodiscard]] int find(int count, int from, const std::function<juce::String(int)>& wordsOf) const;
    };

    /** The browser's doings on a synth: its saved sounds read, a load, the audition, the close. The page keeps one
        (the old panel kept its own). */
    class Browsing final
    {
    public:
        explicit Browsing(SynthAudioProcessor&);

        /** How the audition reaches the synth; the synth's own by default (preview), the panel's to catch up. */
        struct Hooks
        {
            std::function<void(int sound, const juce::String& kind)> preview;
            std::function<void()> endPreview;
            std::function<void(const juce::String& kind)> playPhrase;
            std::function<void()> stopPhrase;
            std::function<bool()> phrasePlaying;
        };
        Hooks hooks;

        /** The saved sounds read again when the folder changed (the model's ids too). True when they changed. */
        bool readMine();
        /** The next readMine reads, whatever the folder (a kind written into a file). */
        void forgetMine() { mineFiles = { juce::File("?") }; }
        [[nodiscard]] const std::vector<Sound>& mine() const noexcept { return mineSounds; }
        [[nodiscard]] const std::vector<Sound>& source(Tab t) const { return t == Tab::mine ? mineSounds : factorySounds(); }
        [[nodiscard]] const Sound* soundById(int id) const;

        /** The sound a layer has in work (an audition leaves it) by the browser's ids, -1 for none or one the bank
            does not have. */
        [[nodiscard]] int loadedIn(int layer) const;
        /** The layer the browser follows: Load into's, A for the whole sound. */
        [[nodiscard]] int shownLayer() const;
        /** The layers that have sound `id` loaded, as its row's mark says (WP14): "A", "B", "AB" or empty. */
        [[nodiscard]] juce::String marksOf(int id) const;
        /** Whether a click on sound `id` would load what is loaded already, so it does nothing (WP14): into a layer, that
            layer has it; whole, layer A has it and layer B has it too (a sound of both layers) or is empty. */
        [[nodiscard]] bool loadsNothingNew(int id) const;

        /** A click, an arrow key: the audition ended, the sound loaded as Load into says. False: nothing new, nothing done. */
        bool load(int id);
        /** A row menu's Load into layer A or B: the player's pick too (SynthAudioProcessor::PlayersPick). */
        void loadInto(int id, int layer);
        /** A row's play button (D390, D412, WP14): a second on its row ends the audition; while its phrase plays, a stop;
            on the sound loaded (`loaded`, the browser's id of the layer it follows), its phrase alone; else the sound put
            in for the moment with its kind's phrase. */
        void audition(const Sound&, int loaded);
        /** The audition's sound in work back, its phrase stopped; nothing while none runs. True when one ran. */
        bool endAudition();
        /** Enter: the auditioned sound kept as a pick. The caller closes. */
        void enter();
        /** The browser closed: the audition ended, the phrase stopped, Load into back to Whole. */
        void close();
        /** The sound whose phrase plays now, -1 none. */
        [[nodiscard]] int phrasePlaying() const;

        int previewing = -1; // the sound an audition put in
        int phraseOf = -1;   // the sound whose phrase was asked for last

    private:
        SynthAudioProcessor& synth;
        std::vector<Sound> mineSounds;
        juce::Array<juce::File> mineFiles { juce::File("?") }; // never a real list: the first read reads
    };

    /** The row menu (chunk 6, D415, D596) of sound `sound`, without "Back": Load into layer A and B (dim for a sound of
        both layers), Rename…, Kind ›, Delete… and Show in folder for a saved sound. Its head the sound's name. */
    [[nodiscard]] menu::Spec rowMenu(const InterfaceModel&, int sound, const juce::String& name);
    /** What a pick of that menu asks of the caller: Rename… and Delete… open the caller's own boxes. */
    enum class RowPick { none, done, rename, remove };
    /** Does a pick that needs no box (a load into a layer, a kind, Show in folder). */
    RowPick doRowPick(Browsing&, InterfaceModel&, int sound, int menuId);

    // ---- Save sound (D417, D427, D425) ------------------------------------------------------------------------------
    /** What the box starts from: the proposed name (K7), the sound's kind, Own tempo as the sound has it and whether
        this build keeps a tempo with a sound at all, the tempo it would keep. */
    struct SaveStart
    {
        juce::String name, kind;
        bool ownTempo = false, tempoApplies = false;
        float tempo = 120.0f;
    };
    [[nodiscard]] SaveStart saveStart(const SynthAudioProcessor&);
    /** Own tempo's hint: "Own tempo: the sound brings the tempo in use, 120.0 BPM, when it loads". */
    [[nodiscard]] juce::String ownTempoWords(float tempo);
    /** "Name already in use" while typing: the clean name is a saved sound's. */
    [[nodiscard]] bool nameTaken(const juce::String& typed);
    /** The Recycle Bin, or the Trash on the Mac. */
    [[nodiscard]] juce::String binName();

    struct Saved
    {
        enum class Is { saved, replace, notMoved, failed, nothing } is = Is::nothing;
        juce::String name;  // the clean name it saved, or asks to replace
        juce::String words; // a failure's notice; notMoved: the old one kept in the Replace step
    };
    /** Save (or, with `replace`, the Replace step's): a taken name asks Replace; Replace moves the old file to the Bin
        first; saved with the kind (empty: none) and, where it applies, Own tempo; the model reads its saved sounds again. */
    Saved save(SynthAudioProcessor&, const juce::String& name, const juce::String& kind, bool ownTempo, bool replace);
}
