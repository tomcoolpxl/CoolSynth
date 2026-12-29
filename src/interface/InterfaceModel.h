#pragma once

#include <cstdint>

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

class SynthAudioProcessor;

/*
    The V3 interface's logic (docs/interface-v3.md, decisions D140-D147), independent of drawing:
    navigation E ("one map per section"), Home as the sound browser and live page, the type list,
    knobs, faders with pickup, and what the MiniLab's own screen and pads show. The on-screen panel
    and the MiniLab driver both drive one instance and read it back. Message thread only.
*/
namespace coolsynth::ui
{
    enum class Tint { sound, shape, motion, effects, perform, home, stop, play, record, partB }; // partB: Home while part B is on (D185)

    /** The colour of a tint, as on the panel and the mock-up. */
    [[nodiscard]] juce::Colour tintColour(Tint tint) noexcept;

    /** What makes a preset's sound, for the pills in the software sound browser (D169, docs/interface-v3.md 6):
        one label per engine its generator slots use, in slot order (part A, then part B where the preset plays
        it), at most three: VA, Sample, FM, WT, Grain, Physical; Noise only when no other engine plays. */
    [[nodiscard]] juce::StringArray enginePills(int factoryPreset);
    /** The same rules on any sound: `entry(parameter id, default)` gives a slot type's or the part mode's name. */
    [[nodiscard]] juce::StringArray enginePillsOf(const std::function<juce::String(const juce::String& id, const juce::String& otherwise)>& entry);

    struct Page
    {
        juce::String name;
        std::array<juce::String, 4> ids;    // parameter IDs for knobs 1-4; empty: no parameter
        std::array<juce::String, 4> labels; // names to show; empty: the parameter's own name
    };

    struct Slot
    {
        juce::String code;     // "G1", "P2", "E1", "F3"
        juce::String label;    // "Gen 1", "Amp env", "Master 3"
        juce::String typeId;   // the type parameter, empty for slots with one type
        juce::String typeName; // "VA", "Ladder", "Env", "LFO"
        bool empty = false;
        std::vector<Page> pages;
    };

    struct SectionRow
    {
        juce::String label;  // "mixed", "in a row", "envelopes", ...
        std::vector<int> slots;
        juce::String joiner; // "+", "→" or empty
        juce::String after;  // "→ Shape" or empty
    };

    struct KnobView
    {
        juce::String role;  // "Tone", "knob 1", ...
        juce::String name;  // what the knob changes; "—" when nothing
        juce::String value; // its value as text
        float normalised = 0.0f;
        bool active = false;
        bool pending = false; // an instrument chosen but not loaded yet: press or click to load (D156)
        bool idle = false;    // it can be set, but does nothing now (D201): shown dimmed, `why` says when it acts
        juce::String why;     // "both layers", "arp off", "B empty", "layer empty"
        juce::String step;    // what wakes it, "turn on Arp" (WP26, D489); empty while it acts
    };

    /** Why a setting does nothing now and what wakes it (D201, D404; WP26 and D489): the reason ("arp off"), the step
        a player takes ("turn on Arp"), and where one action does it, the knob menu's first line ("Turn on Arp") with
        what it sets. An empty reason: the setting acts. InterfaceModel::idleOf. */
    struct Idle
    {
        juce::String reason, step;
        juce::String action;                              // the menu's line; empty where no one action does it
        std::vector<std::pair<juce::String, float>> sets; // what the action sets, normalised, as one undo step
        int chooseSoundFor = -1;                          // the action opens the sound list for that layer
        int unsolo = -1;                                  // the action ends that layer's solo
        [[nodiscard]] bool idle() const noexcept { return reason.isNotEmpty(); }
        /** The hint line's words after "idle: ": "arp off, turn on Arp". */
        [[nodiscard]] juce::String words() const { return step.isEmpty() ? reason : reason + ", " + step; }
    };

    struct ListView
    {
        juce::String title;               // "CATEGORIES", "OUTRUN", "TYPE G1"
        juce::StringArray rows;
        std::vector<juce::StringArray> pills; // per row, the sound's engines (sound lists only; the panel's own screen)
        int cursor = 0;
        int used = -1;                    // the row playing or in use, -1 none
        bool firstRowIsBack = false;
    };

    struct TrailItem
    {
        juce::String text;
        juce::String mark; // "◎" (main knob), "5" (knob 5) or empty
        bool current = false;
    };

    struct DeviceScreen
    {
        juce::String line1; // small: where you are
        juce::String line2; // big: what the main knob is on
        int position = 0;   // the scroll marker, 0..127
    };

    struct Popup
    {
        juce::String name;
        juce::String value;
        float normalised = 0.0f;
        bool fader = false;
        int serial = 0;    // grows with every new pop-up
        int control = -1;  // knob 1-8 or fader 0-3 that raised it; pageControl for a page change
        /** A page change's pop-up: the MiniLab shows the page on line 1 already (WP26 C6: not knob 5's). */
        static constexpr int pageControl = -2;
    };

    class InterfaceModel
    {
    public:
        enum class View { home, section };
        static constexpr int sectionCount = 4;   // Sound, Shape, Motion, Effects
        // Macros, Macros 5-8, Arp, Groove, Chord, Voice, Layers (D196). The second Macros page, for the sound's macros
        // 5 to 8 (D380), comes after the first (D385).
        // Then the Amp (WP06, D379): the layer's Amp card's four (level, pan, pitch, velocity), where a click on that
        // card puts a controller's knobs; last, so the pages before keep their places.
        static constexpr int livePageCount = 8;
        static constexpr int macrosPage = 0, moreMacrosPage = 1, arpPage = 2, groovePage = 3;
        static constexpr int voicePage = 5, layersPage = 6, ampPage = 7;
        /** The Layers page's actions, for the layer Home is on (D196). */
        [[nodiscard]] juce::StringArray layerActionNames() const { return layerActionNames(currentPart); }
        /** The same actions worded for a layer (0 A, 1 B): a right click on its panel on the screen offers them. */
        [[nodiscard]] juce::StringArray layerActionNames(int layer) const;
        /** One of those actions, for that layer (an index into layerActionNames). */
        void doLayerAction(int action, int layer);
        /** The notice for one of those actions once done (WP15 bundle 7): "Copied layer A to layer B", "Swapped layers A and
            B", "Doubled A onto B: Detune 14.0 ct, Spread 50%, both levels 3 dB down", "Copied A to B an octave down, its
            level 6 dB down"; empty for Solo and Empty layer, which show themselves. */
        [[nodiscard]] juce::String layerActionNotice(int action, int layer) const;
        /** The layer heard alone, or -1 (D196): the tabs' menu lights its Solo (D404). */
        [[nodiscard]] int soloLayer() const noexcept;
        /** Empties that layer, its edit kept to go back to, as the list's "Clear layer" row does (D194; the tab's menu, D404). */
        void clearLayer(int layer);

        explicit InterfaceModel(SynthAudioProcessor& processor);

        // ---- Input ------------------------------------------------------------------------
        void turnMain(int steps);
        /** Every step the main knob was turned, from anywhere (the screen, the wheel, the keys, the MiniLab): the
            screen's knob turns with them (D193). Knob 5's page turns likewise. */
        [[nodiscard]] std::int64_t mainTurnCount() const noexcept { return mainTurns; }
        [[nodiscard]] std::int64_t pageTurnCount() const noexcept { return pageTurns; }
        void pressMain();
        /** The old screen's knobs 1-4 and 6-8; the tests and the old parts only. A controller's knobs are below. */
        void turnKnob(int knob, int steps, bool fine);
        /** A controller's knob 1-8 turned `counts` (D200): about 40 to a quarter turn on a MiniLab. A number moves a
            step per count; a switch a step per 10 counts and a list an option per 6, so they do not race. The knob
            holds the setting of the controller's page (WP11 bundle 4). */
        void turnKnobFromDevice(int knob, int counts, bool fine);
        static constexpr int countsPerSwitchStep = 10;
        static constexpr int countsPerListStep = 6;
        /** A click on knob 1-4 (the panel's knob or its card): loads the instrument it shows, if one is waiting. */
        void pressKnob(int knob);
        /** Faders 0-3; with pickup the value takes over only once it meets the stored one. */
        void moveFader(int fader, float value01, bool pickup);

        // ---- Any controller (D211) ---------------------------------------------------------------
        /** A controller's knob with end stops on knob 1-8, moved from `from` to `to` (0-127): value scaling. The value
            moves the way the knob does, by the share of the room each has left that way, so the two meet at the ends
            and the sound never jumps. A list, a switch or an instrument moves an option each time the scaled place
            passes the next one. */
        void moveKnobFromController(int knob, int from, int to);
        /** A controller's control tied to one sound setting: moved by value scaling, or turned by steps. */
        /** 0.35.0 (D669): `low` and `high` (the setting's own 0-1) the part of its range the control sweeps: the control's
            bottom gives low and its top high, low over high turned round; the whole range by default. */
        void moveSettingFromController(const juce::String& parameterId, int from, int to, float low = 0.0f, float high = 1.0f);
        void turnSettingFromController(const juce::String& parameterId, int steps, bool fine, float low = 0.0f, float high = 1.0f);
        /** A setting's name as the panel shows it ("Cutoff"). */
        [[nodiscard]] juce::String settingName(const juce::String& parameterId) const;

        // ---- The new panel's gestures (D375, WP03); setNormalised stays for controllers and the MiniLab ----------
        /** A drag: begin once, set as often as needed, end once. One undo step. */
        void beginDrag(juce::RangedAudioParameter&);
        void dragTo(juce::RangedAudioParameter&, float normalised);
        void endDrag(juce::RangedAudioParameter&);
        /** One step from a wheel or a key: steps within 300 ms of each other share one undo step. */
        void nudge(juce::RangedAudioParameter&, float byNormalised);
        static constexpr double nudgeJoinMilliseconds = 300.0;
        /** Back to the parameter's default, one undo step. */
        void resetToDefault(juce::RangedAudioParameter&);
        /** A refusal on the hint line, said over what is being said (WP15 bundle 6: a typed text that says no value):
            the next notice, marked important. */
        void refuse(const juce::String& words);
        /** Words on the hint line for a while, not a refusal (WP31: a click on a free "+"). */
        void say(const juce::String& words);
        /** True when the last notice is a refusal. */
        [[nodiscard]] bool noticeImportant() const noexcept { return importantNotice; }
        /** Locked through sound changes (WP11 bundle 3): its knob shows a padlock on its cap, its value lettered as unlocked; a slot's
            setting only while the slot holds the type it was locked on (WP15 E7). */
        [[nodiscard]] bool isLocked(const juce::RangedAudioParameter&) const;
        /** "locked on Ladder" when a lock on this setting waits for another type than the slot holds; else empty. */
        [[nodiscard]] juce::String lockElsewhere(const juce::RangedAudioParameter&) const;
        /** A locked setting's name as its lock means it: "Cutoff", or "Cutoff (Ladder)" while the slot holds another type. */
        [[nodiscard]] juce::String lockedName(const juce::String& parameterId) const;
        /** Runs an edit of its own gestures as one undo step joined with the last one made under the same key within
            300 ms (a turn of its own, Volume's, by the wheel or the keys: WP15 E8). */
        void asJoinedStep(const void* key, const std::function<void()>& edit);
        /** Sets the type of a slot and its values to that type's defaults, as one undo step. */
        void setSlotType(int layer, int section, int slot, int typeIndex);
        /** Change type by the slot's type parameter ("pA.p1.type"), as the type list, the MCP and setSlotType do: the
            new type's own starts, the slot's own file let go where the new type plays none (WP15 E4), one undo step
            named `stepName`. False when it has no such type or already is it. */
        bool changeType(const juce::String& typeId, int typeIndex, const juce::String& stepName);
        /** What the last change of type did beside the type, for its notice ("2 modulations removed"); empty for none. */
        [[nodiscard]] const juce::String& typeChangeWords() const noexcept { return typeChangeSaid; }

        // ---- The mouse on the screen ----------------------------------------------------------
        /** A click on a row of the list in view: moves there and presses (opens, loads, goes back, sets the type). */
        void clickListRow(int row);
        /** The new panel's sound list (D404's fault): the rooms, a room's sounds, the kinds or what a search found, and
            worked as such, whatever a controller's knobs are on (a section, a slot's type list, the Layers page). A click
            on a card leaves the model in a section; the closed lid's list stays a list of sounds. */
        [[nodiscard]] ListView browserList() const;
        void clickBrowserRow(int row);
        void turnBrowser(int steps);
        /** A controller's browse knob (D411): with the lid open it steps the card a controller's knobs are on along the
            filled cards of the layer in view (the sources, Amp EG, the filters, EG, Voices, the effects, the master
            effects), and the knobs follow; with the lid closed it scrolls the sound list. A type list open on a
            controller's screen takes it first. */
        void browseKnob(int steps);
        /** Where a controller's knobs are (D406): a slot (section 0 sources, 1 filters, 3 effects) or the Amp EG, EG or
            Voices card of a layer (WP34: `amp` Amp EG, `notes` EG in the Notes card's place, `voices` the voice settings
            with the Notes card's arp and chord, D522; the panel shows these in the tab row); none on the macros or another
            of Home's pages. */
        struct KnobsCard
        {
            int layer = -1, section = -1, slot = -1;
            bool amp = false, notes = false, voices = false;
            [[nodiscard]] bool none() const noexcept { return layer < 0; }
            bool operator==(const KnobsCard&) const = default;
        };
        [[nodiscard]] KnobsCard knobsCard() const;
        /** A controller is there: the MiniLab on its driver, or a mapping with links while the app has a MIDI input open
            (a plugin's host decides that, so there it is a mapping with links). D406's outline and K11's badges show
            then; with none, the panel as without a controller. */
        [[nodiscard]] bool controllerSetUp() const;
        /** The controller has knob 1-8 / fader 1-4: the MiniLab all; another controller the places its setup links. Not
            one a learned setting has (K5): it moves that setting, not the card's knob. */
        [[nodiscard]] bool controllerHasKnob(int knob) const;
        [[nodiscard]] bool controllerHasFader(int fader) const;
        /** K11: the controller's marks on the panel knob of this setting, as the controller holds it now: "1" to "8" for
            its knobs (the lid's and the page's), "F1" to "F4" for its faders, a learned control's own ("CC74", a pad's
            "P3", a key's "N60"). Empty with no controller. */
        [[nodiscard]] juce::StringArray controllerBadgesOf(const juce::String& parameterId) const;
        /** The same for several settings at once, in their order: the page worked out once. */
        [[nodiscard]] std::vector<juce::StringArray> controllerBadgesOf(const juce::StringArray& parameterIds) const;
        /** K10: a free knob (no name, no routing reads it, no pin: WP31), as the Pinned strip's "Free"; a free 5 to 8
            still shows its default. */
        [[nodiscard]] bool macroIsFree(int macroIndex) const;

        // ---- The eight knobs: pins (0.10.3, WP31, D502). Knob numbers 1 to 8. -----------------------------------
        enum class KnobKind { free, pin, defaultPin, macro };
        [[nodiscard]] KnobKind knobKind(int knobNumber) const;
        [[nodiscard]] bool knobIsPin(int knobNumber) const { return knobKind(knobNumber) == KnobKind::pin; }
        /** The setting the knob moves: its pin, else its default (5 to 8 while free), else null (D467 K10 before). */
        [[nodiscard]] juce::RangedAudioParameter* knobTarget(int knobNumber) const;
        /** Only a pin's setting, null for a default. */
        [[nodiscard]] juce::RangedAudioParameter* pinTargetOf(int knobNumber) const;
        /** The knob (1 to 8) a setting is pinned on, 0 for none. */
        [[nodiscard]] int pinnedKnobOf(const juce::String& parameterId) const;
        /** The knob's name: a rename, a pin's setting's ("Cutoff"), a default's ("Glide A"), a macro's; "Macro N" or
            "Free" otherwise. */
        [[nodiscard]] juce::String knobName(int knobNumber) const;
        /** Where a setting lives, short: "A Ladder", "B Env 2", "Master Reverb"; empty for the sound's own settings.
            between: the words between its layer and its slot's name (" · " for the panel's card words, "A · Ladder"). */
        [[nodiscard]] juce::String settingWhere(const juce::String& parameterId, const juce::String& between = " ") const;
        /** The setting a knob's turns are worked out for: a pinned or default knob's target (a list steps, semitones step,
            WP31), else the knob's own. */
        [[nodiscard]] static const juce::RangedAudioParameter& stepRuleOf(const juce::RangedAudioParameter& p);
        /** A pin's tag on the Pinned strip (WP31 "The tags"): its words ("A · Ladder", "Master · Reverb", "A · Env 2",
            "Always", "Faders", "Layers") and its section, as the lanes are coloured. */
        enum class Section { sources, filters, effects, amp, modulation };
        struct PinTag
        {
            juce::String words;
            Section section = Section::amp;
        };
        [[nodiscard]] PinTag pinTagOf(const juce::String& parameterId) const;
        /** How many settings a macro moves (its routings' targets, each once). */
        [[nodiscard]] int macroSettingCount(int knobNumber) const;
        /** The knob's tag as the strip prints it: a pin's where, "Macro · 3 settings", "Default"; empty for a free knob. */
        [[nodiscard]] juce::String knobTag(int knobNumber) const;
        /** "Pin to knob ›"'s row for knob N with `parameterId` (WP31): "3  Free", "5  Glide A · default", "2  Replace
            Swell · macro, 3 settings", "1  Cutoff · pinned here ✓", "1  Replace Cutoff · A Ladder". */
        [[nodiscard]] juce::String pinRowWords(int knobNumber, const juce::String& parameterId) const;
        /** "Env 2 and LFO 1 move it": the routings that move a setting now, or empty. */
        [[nodiscard]] juce::String movedBy(const juce::String& parameterId) const;
        /** Pins and macros, not defaults or free knobs: the Pinned button's count. */
        [[nodiscard]] int pinnedCount() const;

        // ---- A controller's eight knobs: pages of 8 (WP11 bundle 4, D447, D448) ---------------------------------
        /** Eight knobs' settings: a card's in its own order (its four main knobs on knobs 1-4, a place it leaves empty
            left still, then the rest), eight a page; or the sound's 8 macros. */
        struct KnobPage
        {
            juce::String name;                  // "Ladder 1", "Amp 1", "Macros"
            std::array<juce::String, 8> ids;    // empty: that knob holds nothing on this page and stays still
            std::array<juce::String, 8> labels; // the names the card letters
        };
        static constexpr int knobsPerPage = 8;
        /** The card a controller's knobs follow: the open card with the lid open (knobsCard), none with it closed or
            on no card, where they hold the 8 macros. */
        [[nodiscard]] KnobsCard controllerCard() const;
        /** A card's pages of 8; the macros' one page for none. */
        [[nodiscard]] std::vector<KnobPage> knobPagesOf(const KnobsCard&) const;
        /** A card by the panel's words, for the DAW's remote control pages: "A · Ladder", "A · Amp EG", "Master ·
            Reverb"; "Macros" for none. No slot code since 0.30.0. */
        [[nodiscard]] juce::String cardWhere(const KnobsCard&) const;
        /** The panel's words for the same card (0.11.0, WP34 bundle 3): a slot by its name, "A · Ladder", "Master ·
            Reverb 2"; the rest as cardWhere. Since 0.30.0 the same as cardWhere. */
        [[nodiscard]] juce::String panelWhere(const KnobsCard&) const;
        /** The filled cards of a layer in the rack's order (sources, Amp EG, filters, EG, Voices, inserts; none of an
            empty layer's), and the master's filled effects. Voices sits where 0.10.3's Notes card did, after EG (D522). */
        [[nodiscard]] std::vector<KnobsCard> cardsOf(int layer) const;
        [[nodiscard]] std::vector<KnobsCard> masterCards() const;
        /** The controller's page now: its index in its card's pages (each card keeps its own), the page, how many. */
        [[nodiscard]] int controllerPageIndex() const;
        [[nodiscard]] int controllerPageCount() const;
        [[nodiscard]] KnobPage controllerPage() const;
        /** Pages inside the card: the learned Page button steps on and round (`wrap`), Shift with the browse knob steps
            and stops at the ends. A card of one page stays. */
        void stepControllerPage(int steps, bool wrap);
        /** The setting a controller's knob 1-8 moves now, or null: a blank of the page, or a setting its type leaves unused. */
        [[nodiscard]] juce::RangedAudioParameter* controllerKnobParameter(int knob) const;
        /** What a controller's knob 1-8 holds, as the old screen's knob(): its name, value and the rest. */
        [[nodiscard]] KnobView controllerKnob(int knob) const;
        /** Turns a controller's knob 1-8 by steps (an instrument shows its choice; a press loads it, as pressKnob). */
        void turnControllerKnob(int knob, int steps, bool fine);
        void pressBrowser();
        void browserBack();
        /** The panel's list (D389, WP10 chunk 6): the cursor moved by the arrow keys or the wheel loads the sound it
            lands on, so the lit row and the lamp are one row; above the rooms it only moves. It plays nothing. */
        void cursorBrowser(int steps);
        /** The sound a row of browserList() is (a factory sound's index, a saved sound's id from mySoundBase), or -1
            for "‹ Back", a room, a kind and the rows above the rooms. */
        [[nodiscard]] int browserRowSound(int row) const;
        [[nodiscard]] juce::String soundNameOf(int sound) const { return soundName(sound); }
        [[nodiscard]] static bool soundIsMine(int sound) noexcept { return sound >= mySoundBase; }
        /** A saved sound's file, or none. */
        [[nodiscard]] juce::File soundFile(int sound) const;
        /** A sound of both layers, which loads whole (D194, D415): the row menu's two loads are dim for it. */
        [[nodiscard]] bool soundFillsBothLayers(int sound) const;
        /** The row menu's "Load into layer A / B", the browser's Load into A or B: into that layer. */
        void loadSoundInto(int sound, int layer);
        /** A sound loaded whole (WP14: a load replaces the whole sound): the list's click, its arrows, the top bar's
            arrows, the MiniLab's browse knob, the browser's Load into Whole. A factory sound as a host loads it, a saved
            sound whole; one undo step; the edit kept for the Undo row (D225). */
        void loadSoundWhole(int sound);
        /** Where the browser loads (WP14): -1 the whole sound, 0 layer A, 1 layer B. Whole at the start and each time
            the browser closes; nothing else loads into a layer unless the player picks it there or in a row menu. A
            project keeps it with the lid and the tab (0.9.6, TODO 62). */
        [[nodiscard]] int loadTarget() const noexcept { return loadInto; }
        void setLoadTarget(int layer);
        /** A sound loaded as the browser's Load into says: whole, or into its layer. */
        void loadSoundTargeted(int sound);
        /** The layer "Clear layer" clears from the list and from the browser on Whole (WP14): B while B has a sound,
            else A, so a sound of one layer is cleared and a second layer goes first. */
        [[nodiscard]] int clearTarget() const;
        /** The layer whose sound the list lights and the arrows step from (WP14): A, or B when only B plays. */
        [[nodiscard]] int soundLayer() const;
        /** The row menu's Rename… (D427): `taken` when another saved sound has the name and replace is false; with
            replace, that one goes to the Recycle Bin. The list follows. */
        enum class FileResult { done, taken, failed };
        FileResult renameSound(int sound, const juce::String& newName, bool replace);
        /** 0.22.0 (D596): the browser row menu's Kind ›: a saved sound's kind (one of soundKinds(), empty for none) set
            in its file; the sound playing from that file takes it too. False when the file could not be written. */
        bool setSoundKind(int sound, const juce::String& kind);
        /** A saved sound's kind as its file holds it, empty for none or a factory sound. */
        [[nodiscard]] juce::String kindOfSound(int sound) const;
        /** Would `newName` take the name of another saved sound than `sound`'s (the Rename box's "Name already in use")? */
        [[nodiscard]] bool nameTakenFor(int sound, const juce::String& newName) const;
        /** The row menu's Delete… (D425): to the Recycle Bin; false and the hint line's notice when it could not. */
        bool deleteSound(int sound);
        /** The row menu's "Show in folder" (D427): the file shown in the computer's file window. */
        void showSoundInFolder(int sound) const;
        /** The top bar's Revert (D430, D442): the sound as loaded, its edit kept for the list's Undo row. */
        void revertSound();
        /** A click on a slot of the section map: focuses it. */
        void clickSlot(int slot);
        /** A block of the layer screen's chain clicked (D226): that layer's section, on that slot; the slot already
            open there, clicked again: its type list, as clickSlot. */
        void openSlot(int layer, int section, int slot);
        /** A layer's sound name on the layer screen clicked (D226): Home, on that layer, its list on the sound the
            layer plays, to choose another for it. */
        void openHomeFor(int layer);
        /** The Amp EG or EG card clicked (0.12.2): the card in hand, as the browse knob makes it; Amp EG is Home's Amp
            page, EG Home's Voice page held on EG (D522). */
        void takeEnvelopeCard(int layer, bool ampEg);
        /** The new panel's buttons before and after the sound's name (D375, WP04): the sound before or after the one
            the layer in view plays, in its room (or kind, or what a search found), loaded as a click on its row is. */
        void stepSound(int direction);
        /** A click on a page tab: the live page in Home, the focused slot's page in a section. */
        void clickPage(int page);
        /** One level up (D181): closes the type list, leaves a sound list for the rooms, a section for Home. */
        void back();
        /** A click on an item of the trail (D181): Categories, the room, the sound go there; the item on the main
            knob presses it; the page item turns to the next page. */
        void clickTrail(int item);

        // ---- State ------------------------------------------------------------------------
        [[nodiscard]] View view() const noexcept { return currentView; }
        [[nodiscard]] int section() const noexcept { return currentSection; }
        [[nodiscard]] int part() const noexcept { return currentPart; }
        /** The layer whose tab was last in view (ViewState::lastLayerTab, D404), A at the start and after a reset: the
            Arp box's and the keys' layer. Sounds no longer load by it (WP14: the hidden Into is gone). */
        [[nodiscard]] int loadLayer() const noexcept;
        /** That layer's tab becomes the one last in view, and the lid opens on it. */
        void setLoadLayer(int layer);
        /** A layer's tab opened (WP15 E10, one layer in view): the card pressed last and a controller's knobs move to
            that layer, onto the same card there (the same slot code, its Amp or Notes, a master effect as it is), else
            onto its first filled card; GLIDE follows (PlayStrip binds the layer's). Nothing while that layer is already
            the one; the Matrix tab moves nothing. */
        void followTab(int layer);
        /** The layer the sections edit has every generator and processor slot Off: it is left out (D190). */
        [[nodiscard]] bool currentLayerEmpty() const;
        /** For the layer screen (D195): a layer is empty, what it plays, and the layer mode in words. */
        [[nodiscard]] bool layerEmpty(int layer) const;
        [[nodiscard]] juce::String layerSoundName(int layer) const;
        [[nodiscard]] juce::String layerModeText() const;
        /** A whole-numbered setting's value as set (a choice's index, an int), or otherwise when there is none. */
        [[nodiscard]] int wholeValueOf(const juce::String& id, int otherwise) const;
        [[nodiscard]] bool typeListOpen() const noexcept { return typeList.open; }
        [[nodiscard]] bool inCategory() const noexcept { return browser.inCategory; }
        [[nodiscard]] int livePage() const noexcept { return currentLivePage; }
        [[nodiscard]] int revision() const noexcept { return changeCount; }

        /** Shift held on the MiniLab, shared with the panel so its Shift lights and acts too. */
        void setHardwareShift(bool held) noexcept { hardwareShift = held; touched(); }
        [[nodiscard]] bool hardwareShiftHeld() const noexcept { return hardwareShift; }

        /** Hold and Oct -/+ on the screen (D184), for whoever has no MiniLab; the octave shifts the screen's keys.
            Hold is one state with the arp's (0.43.0): with the arp on it is the arp's Hold (arpLatch) itself, lit
            while that is on, a press switching it as one undo step; with the arp off it holds the notes like a
            sustain pedal (the app's own, not saved), let go when a MiniLab connects, which has its own. */
        void toggleHold();
        [[nodiscard]] bool holdOn() const;
        /** Whether Hold is the arp's Hold now: the arp is on. */
        [[nodiscard]] bool holdIsArps() const;
        /** Each frame (LinkBridge::tick): the arp switched on while Hold sustains ends the sustain, and Hold carries on
            as the arp's Hold, switched on; a sound loaded with the arp on brings its own Arp Hold instead. */
        void followArp();
        void shiftOctave(int steps);
        [[nodiscard]] int octaveShift() const noexcept { return octave; }
        static constexpr int maxOctaveShift = 3;
        /** The standalone app's MiniLab driver says whether the MiniLab is there; the plugin never does. */
        void setHardwareConnected(bool connected);
        [[nodiscard]] bool hardwareConnected() const noexcept { return hardware; }

        /** The player's keyboard over the screen's keys (D192, D203, D218): the MiniLab's 25 keys while it is
            connected, else the size chosen in Preferences; 0, no line. Its place goes by the notes it plays, as no
            keyboard says where its octave buttons put it: a key played outside the keys it was thought to have moves
            them, by whole octaves, as little as holds that key. */
        [[nodiscard]] int keyboardKeys() const noexcept;
        [[nodiscard]] int keyboardLowKey() const noexcept;
        [[nodiscard]] int keyboardKeySpan() const noexcept { return juce::jmax(0, keyboardKeys() - 1); }
        void keyPlayed(int note) noexcept;
        /** Where a keyboard of that size starts without an octave shift: C3 (48) for 25 and 37 keys (the MiniLab's),
            C2 (36) for 49 and 61, A0 (21) for 88. */
        [[nodiscard]] static int homeLowKey(int keys) noexcept;

        // ---- What to show -----------------------------------------------------------------
        [[nodiscard]] static juce::String sectionName(int section);
        [[nodiscard]] static Tint sectionTint(int section) noexcept;
        [[nodiscard]] std::vector<Slot> slotsOf(int section) const { return slotsOf(section, currentPart); }
        [[nodiscard]] std::vector<Slot> slotsOf(int section, int layer) const; // either layer's, for the layer screen (D226)
        /** The slot the knobs are on in a section; -1 while another section, Home or the other layer is open. */
        [[nodiscard]] int openSlotOf(int layer, int section) const noexcept;
        [[nodiscard]] static std::vector<SectionRow> rowsOf(int section);
        [[nodiscard]] int slotIndex(int section) const noexcept { return slotCursor[static_cast<std::size_t>(section)]; }
        [[nodiscard]] int pageIndexOf(int section, int slot) const;
        [[nodiscard]] Slot currentSlot() const;
        /** The Effects section is on a slot of the chain at the end (F1-F6), which belongs to neither layer (D195). */
        [[nodiscard]] bool editingMaster() const;
        [[nodiscard]] Page currentPage() const;               // section page, or the live page in Home
        [[nodiscard]] Page livePageAt(int livePage) const;    // one of Home's live pages, for the CLAP pages (D216)
        [[nodiscard]] juce::StringArray livePageNames() const;
        [[nodiscard]] Tint pageTint() const noexcept;         // the colour of knobs 1-4
        [[nodiscard]] KnobView knob(int knob) const;          // 1-4 and 6-8
        /** Why a setting does nothing now, or empty when it acts (D201, D404): "layer empty", "solo", "arp off", "Mode
            Legato", "Unison 1", "not routed" and the rest of idleOf. Still turnable; the panel draws it pale. */
        [[nodiscard]] juce::String idleReason(const juce::String& parameterId) const { return idleOf(parameterId).reason; }
        /** The reason with its step and action (WP26, D489): also wherever a switch or a mode elsewhere makes the
            setting do nothing (IdleRules.cpp, each condition held by a render in "Idle knobs (0.9.8)"), an LFO, an
            envelope or a named macro nothing reads ("not routed"), and the faders of an empty or muted layer. */
        [[nodiscard]] Idle idleOf(const juce::String& parameterId) const;
        /** A Sample slot's source (".p1") while it plays a file of the player's: the file's name ("kick-07"), a kit's
            "Kit: CST2", and " · missing" after it when the file is not there (K15, 0.43.0). Empty for an instrument. */
        [[nodiscard]] juce::String ownFileText(const juce::String& parameterId) const;
        /** Does what an idle setting's action says, one undo step (the knob menu's first line). The sound list for a
            layer (chooseSoundFor) is the panel's to open: false then, and nothing done. */
        bool wake(const Idle& idle);
        [[nodiscard]] ListView list() const;                  // Home or the type list; empty rows in a section
        [[nodiscard]] std::vector<TrailItem> trail() const;
        [[nodiscard]] juce::String mainTurnRole() const;
        [[nodiscard]] juce::String mainPressRole() const;
        [[nodiscard]] juce::String pageKnobRole() const;
        [[nodiscard]] juce::String hint() const;
        /** A word for the screen when a pick did more than its layer (D373): how many so far, and the last one. */
        [[nodiscard]] int noticeSerial() const noexcept { return notices; }
        [[nodiscard]] const juce::String& noticeText() const noexcept { return notice; }
        /** The setting a MIDI learn in this window waits for (WP27 pick 3 A): its knob wears an amber ring and a LEARN tag
            until a control is heard or Escape; empty for none. */
        void setLearnTarget(const juce::String& parameterId)
        {
            if (learnTarget != parameterId)
            {
                learnTarget = parameterId;
                touched();
            }
        }
        [[nodiscard]] const juce::String& learnTargetId() const noexcept { return learnTarget; }
        /** How long the hint line says the notice: 6 s, a controller's word 2 s (WP26 pick 4 A). */
        [[nodiscard]] int noticeMilliseconds() const noexcept { return noticeFor; }
        /** The layers that have `sound` loaded (WP14), its row's mark: "A", "B", "AB" or empty. A ▶ audition in the
            browser leaves it on the sounds loaded. */
        [[nodiscard]] juce::String layerMarksOf(int sound) const;
        /** The first library instrument the sound plays that is not installed, empty when none (a factory sound's, or a
            saved sound's from its file): its row is greyed (WP14, TODO 60; the closed lid's list too, 0.9.6). Reads the
            disk: per row made, not per frame. */
        [[nodiscard]] juce::String soundNotInstalled(int sound) const;
        /** True while the sound's sampled instrument is still being read in: the screen says "Loading..." and the
            keys wait (D154, D156). */
        [[nodiscard]] bool loadingInstrument() const;
        /** The sampled instrument being read in, by the name its slot shows ("Grand Piano"), or empty while none is: the
            hint line says "Loading <instrument>…" until it is ready (D404). */
        [[nodiscard]] juce::String loadingInstrumentName() const;
        /** Tests: stands in for the engine's loading state with that instrument's name (empty: nothing loading);
            nullopt gives the engine's back. */
        void standInLoadingForTesting(std::optional<juce::String> name) { loadingStandIn = std::move(name); }
        /** True while knob 1-4 shows an instrument that is chosen but not loaded (D156). */
        [[nodiscard]] bool choicePending() const noexcept { return pendingChoice.has_value(); }
        /** The MiniLab's screen (D147, D448): with the lid closed the sound list as built; with it open line 1 the card
            the knobs hold ("A · Ladder", "1/2" after it when it has two pages) and line 2, while a knob turns, its
            setting and value ("Cutoff 1.20 kHz"), else the slot ("P2 Ladder"); cut at 18 and 16 characters. */
        [[nodiscard]] DeviceScreen deviceScreen() const;
        static constexpr int deviceLine1Chars = 18, deviceLine2Chars = 16;
        /** How long line 2 says the setting a knob turned, after the last turn. */
        static constexpr juce::uint32 turnShownMs = 1500;
        /** Tests: the last knob turn long past, so line 2 says the slot again. */
        void forgetTurnForTesting() noexcept { popupAt = 0; }
        /** A controller's pads, the MiniLab 3's included, do nothing in CoolSynth (D404, D406): no pad has a call here. */
        /** After a reset: Home, layer A, its first live page (D199). */
        void resetView();
        [[nodiscard]] const Popup& popup() const noexcept { return lastPopup; }
        [[nodiscard]] juce::String playingPresetName() const;
        [[nodiscard]] juce::String faderName(int fader) const;
        [[nodiscard]] float faderValue(int fader) const;
        /** The Master's boost above its top, 0 to 12 dB (D225), and its setting from the screen's fader. */
        [[nodiscard]] float masterBoostDb() const;
        void setMasterBoost(float db);
        /** Volume as it plays (0.11.0 repair): the Boost over 0 dB, "+12.0 dB", else the Master Volume's own text. The
            Volume fader, a knob on Volume and get_sound all read this, so they never differ. */
        [[nodiscard]] juce::String volumeText() const;
        /** The Master fader's whole travel, its 0 dB top and the boost beyond (D225, D228): 0 to 1 is the fader, then
            `masterBoostTravel` more is +12 dB. The screen's fader and the MiniLab's fader 4 both move along it. */
        static constexpr float masterBoostTravel = 0.25f;
        [[nodiscard]] float masterTravel() const;
        void moveMasterAlongTravel(float travel);
        /** A controller's fader at a place on its throw, 0 to 1: the Master's throw is its whole travel, so 0 dB is
            at four fifths and +12 dB at the top, as on the screen (D228, the user's choice). */
        void moveFaderFromController(int fader, float position01);
        [[nodiscard]] float controllerFaderPosition(int fader) const;
        /** The boost's top, +12 dB over the Master Volume's 0 dB (D225). */
        static constexpr float masterBoostMaxDb = 12.0f;
        /** A fader whose travel goes on past its setting's top into a second setting: Volume's, the Master Volume to
            0 dB, then the boost over it on `share` more of the travel (D225, D228). The second setting's id, empty for
            every other setting. The web page draws the fader from it (LinkBridge serves it as the setting's `over`). */
        struct TravelOver
        {
            juce::String setting;
            float share = 0.0f;
        };
        [[nodiscard]] static TravelOver travelOverOf(const juce::String& id);
        /** A place on Volume's whole travel, 0 to 1 (0 dB at 1 / (1 + masterBoostTravel)), as its two settings' places,
            each 0 to 1: the Master Volume's, its top past 0 dB, and the boost's, 0 below 0 dB (the old panel's PlayStrip
            volumeTravel, the MiniLab's fader 4 as moveFaderFromController moves it). */
        struct MasterPlaces
        {
            float master = 0.0f, boost = 0.0f;
        };
        [[nodiscard]] MasterPlaces masterPlacesAt(float place01) const;
        /** Words typed on Volume as its place on the whole travel: over 0 dB the boost ("+6 dB"), else the Master
            Volume's own reading ("-3 dB"); none when the words hold no number. */
        [[nodiscard]] std::optional<float> masterPlaceOfText(const juce::String& typed) const;
        /** Volume's place at a double-click: 0 dB, no boost. */
        static constexpr float masterResetPlace = 1.0f / (1.0f + masterBoostTravel);

        // ---- The bank -----------------------------------------------------------------------
        struct Category
        {
            juce::String name;
            std::vector<int> presets; // indices into the factory bank
        };
        [[nodiscard]] const std::vector<Category>& categories() const noexcept { return bank; }
        [[nodiscard]] int categoryOfPreset(int preset) const noexcept;
        /** Reads the My Sounds folder again and rebuilds the rooms, My Sounds first when it holds anything (D180): or
            the kinds, or what a search found (D373). */
        void refreshMySounds();
        /** A search by name (D373): Home lists every sound, My Sounds too, whose name holds `text`, each with its
            room; an empty text brings the rooms back. Going back from the list, or opening Home, ends it. */
        void setSearch(const juce::String& text);
        [[nodiscard]] const juce::String& searchText() const noexcept { return search; }
        /** True while Home's list is the sounds' list or the rooms': where the search box belongs. */
        [[nodiscard]] bool browsingSounds() const noexcept { return currentView == View::home && ! typeList.open && currentLivePage != layersPage; }
        [[nodiscard]] bool listedByKind() const noexcept { return browser.byKind; }
        /** Saved sounds have ids from here on in the rooms' lists; factory sounds are their bank index. */
        static constexpr int mySoundBase = 1000000;

    private:
        // The browser's rows above the rooms: an edit to go back to (D225), "Empty layer" (D194), and the switch
        // between the rooms and the kinds (D373).
        static constexpr int recallRow = -3, emptyRow = -2, switchRow = -1;
        void leaveCategory();
        /** The browser's own part of turnMain, pressMain and clickListRow, with no touched(). */
        void moveBrowser(int steps);
        void pressBrowserRow();
        void pointBrowserAt(int row);
        struct Browser
        {
            bool byKind = false; // the list by kind instead of by room; kept while this CoolSynth lives, not saved
            bool inCategory = true;
            int category = 0;
            int row = 0; // inside a category: 0 is ‹ Back, 1.. the sounds
        };
        struct TypeList
        {
            bool open = false;
            int row = 0; // 0 is ‹ Back, 1.. the types
        };

        /** A sampled slot's instrument or style: choosing one reads an instrument into memory, so turning only
            shows the choice and a press loads it (D156). */
        struct PendingChoice
        {
            juce::String id;
            int knob = 0;
            float value = 0.0f; // normalised
            int index = 0;      // in the list as browsed: the instruments, then the user's files (D207)
        };
        [[nodiscard]] bool loadsInstrument(const juce::String& parameterId) const;
        void commitPendingChoice();

        /** The user's files and folders (kits) a Sample slot can play after the instruments (D207), read from the User
            folder when browsing starts. With none, one line says where to put them. */
        struct UserEntry
        {
            juce::String name; // the path inside the User folder, forward slashes; empty for the "none yet" line
            bool kit = false;
        };
        std::vector<UserEntry> userEntries;
        juce::uint32 userEntriesReadAt = 0; // when the folder was last read
        juce::String userFolderPath;
        /** Reads the user's folder again. `fromController`: at most once a second, as a controller's knob with end stops
            sends a hundred messages a second and each would read it (review of D211); a turn of a knob reads it each time,
            so files just dropped in show at once. */
        void refreshUserEntries(bool fromController = false);
        /** The layer (0, 1) and generator slot (1..3) of a Sample slot's source (".p1"), or false. */
        [[nodiscard]] bool sampleSourceOf(const juce::String& parameterId, int& part, int& slot) const;
        /** Where the slot's source sits in the browsed list: its instrument, or the user's file after them. */
        [[nodiscard]] int loadedSourceIndex(const juce::RangedAudioParameter& source, int part, int slot) const;
        [[nodiscard]] juce::String userEntryText(int entry) const;
        /** A file of the user's on a knob's two lines (D225): where it is ("Kit: CST2", "CST2/", "Your files"),
            then its name without the extension (a kit: how many files), so a kit and a file in it never look alike. */
        void describeUserFile(const juce::String& file, bool kit, juce::String& where, juce::String& name) const;
        void cancelPendingChoice() noexcept { pendingChoice.reset(); }

        juce::RangedAudioParameter* parameter(const juce::String& id) const;
        void stepParameter(juce::RangedAudioParameter& parameter, int steps, bool fine);
        /** A controller's move of a setting (WP15 E8): moves of one setting within 300 ms of each other share an undo step. */
        void setFromController(juce::RangedAudioParameter& parameter, float normalised);
        void setNormalised(juce::RangedAudioParameter& parameter, float value);
        void raisePopup(const juce::String& name, const juce::String& value, float normalised, bool fader, int control);
        void openHome();
        void openTypeList();
        void chooseType(int typeIndex);
        /** chooseType's work on any slot: the type and its defaults, one undo step. False when nothing changed. */
        bool applyType(const Slot& slot, int typeIndex);
        juce::StringArray typeNames() const;
        juce::String slotKey(int section, int slot) const;
        [[nodiscard]] int playingPreset() const;
        void loadPreset(int preset);
        [[nodiscard]] juce::String soundName(int sound) const;
        [[nodiscard]] juce::StringArray soundPills(int sound) const;
        [[nodiscard]] std::vector<juce::String> faderParameterIds(int fader) const;
        void touched() noexcept; // the revision rises, and with it the processor's structure epoch (D375)

        SynthAudioProcessor& synth;
        juce::AudioProcessorValueTreeState& state;
        std::vector<Category> bank;
        juce::String search; // what Home's list is searched for, or empty (D373)
        std::vector<juce::File> mySoundFiles; // the My Sounds room, A to Z

        View currentView = View::section;
        int currentSection = 0;
        int currentPart = 0;
        int loadInto = -1; // the browser's Load into: -1 whole, 0 A, 1 B (WP14)
        int currentLivePage = 0;
        // WP34 (D522): Home's Voice page holds the Voices card; the browse knob's EG card (Env 2, no Home page of its
        // own) shares that page and is told apart by this; any page click lets it go
        bool egHeld = false;
        std::array<int, sectionCount> slotCursor {};
        std::map<juce::String, int> pageOfSlot;
        std::map<juce::String, int> controllerPageOf; // each card's controller page (WP11 bundle 4), by cardKey
        /** The modulation sources each layer's live routings read (a bit per ModSource), for "not routed" (WP26 E24,
            E25): read again when either epoch moved. */
        [[nodiscard]] std::uint32_t sourcesRead(int layer) const;
        mutable std::array<std::uint32_t, 2> readSources {};
        mutable std::uint32_t readParameterEpoch = 0xffffffffu, readStructureEpoch = 0xffffffffu;
        [[nodiscard]] static juce::String cardKey(const KnobsCard&);
        /** What a knob holding `p` shows, with the page's label when it has one. */
        [[nodiscard]] KnobView viewOf(juce::RangedAudioParameter* p, const juce::String& label) const;
        /** turnKnob's and turnControllerKnob's work once the setting is known; `view` gives the pop-up's words. */
        void turnParameter(juce::RangedAudioParameter* p, int knob, int steps, bool fine, bool mayChooseInstrument,
                           const std::function<KnobView()>& view);
        Browser browser;
        TypeList typeList;
        bool hold = false;     // the screen's Hold as a sustain, while the arp is off (D184)
        std::uint32_t holdLoadsSeen = 0; // followArp: the loads it has seen
        int octave = 0;        // the screen's keys, octaves from C3
        bool hardware = false; // a MiniLab connected
        int keyboardOctave = 0;     // the player's keyboard's octave shift, as its notes tell (D192)
        int keyboardOctaveKeys = 0; // the size that shift was found for: another size starts again at home
        int layerAction = 0;   // the Layers page's action under the main knob (D196)
        std::array<int, 9> deviceCounts {};            // counts not yet a step, per MiniLab knob (D200)
        std::array<juce::String, 9> deviceTargets {};  // what each knob moved last: another target starts afresh
        /** Where value scaling left a controller's knob (D211): its place, finer than the setting keeps it, while the
            setting stays where it was put; anything else moving it starts afresh from where it is. */
        struct ScaledPlace
        {
            juce::String target;
            float position = 0.0f;
            float seenValue = -1.0f; // a number's value as set
            int seenIndex = -1;      // a list's option as set
        };
        std::array<ScaledPlace, 9> scaledKnobs {};
        std::map<juce::String, ScaledPlace> scaledSettings;
        /** Value scaling of `position` (0-1) for a knob moved from h0 to h1 (0-1). */
        [[nodiscard]] static float valueScaled(float position, float h0, float h1) noexcept;
        /** A list of `count` options at `index`, value-scaled: turns it by the options passed. */
        void scaleList(ScaledPlace& place, const juce::String& target, int index, int count, float h0, float h1,
                       const std::function<void(int)>& turn, float low = 0.0f, float high = 1.0f);
        /** A number, value-scaled; true when it moved. `low` and `high`: the part of its range swept (0.35.0). */
        bool scaleNumber(ScaledPlace& place, juce::RangedAudioParameter& p, float h0, float h1, float low = 0.0f, float high = 1.0f);
        void doLayerAction(int action) { doLayerAction(action, currentPart); }
        std::int64_t mainTurns = 0, pageTurns = 0; // steps turned, for the screen's knobs (D193)
        juce::String typeChangeSaid; // what the last change of type did beside the type (WP15 E3, E4)
        Popup lastPopup;
        juce::uint32 popupAt = 0; // when the last pop-up rose, for the MiniLab's line 2 (D448)
        int notices = 0;      // D373
        juce::String notice;
        bool importantNotice = false; // the last notice a refusal (WP15 bundle 6)
        int noticeFor = 6000;         // how long the hint line says it: a controller's word 2 s (WP26 pick 4 A)
        juce::String learnTarget;     // the setting a MIDI learn waits for (WP27 pick 3 A)
        /** A controller's knob that moved nothing, or a setting that does nothing now (WP26 pick 4 A): the hint line says
            it for 2 s, over what is being said, as a refusal; any controller, a plain one with no screen too. */
        void sayForController(const juce::String& words);
        /** "Knob 3" over "Nothing here" on the MiniLab, and the hint line's "Knob 3: nothing on Phaser, it has 2
            settings" (WP26 C1). */
        void sayNothingHere(int knobNumber);
        /** A controller's pop-up for a setting: its value followed by the idle reason when it does nothing now, cut to
            18 characters for the MiniLab ("1/16 arp off"), and the hint line's words for 2 s (WP26 C8, pick 4 A). */
        void raiseSettingPopup(const juce::String& parameterId, const juce::String& name, const juce::String& value, float normalised, int control);
        /** A learned control on a setting the slot's type does not use (WP26 C3): no move, its pop-up and words. */
        void sayUnused(const juce::String& parameterId);
        int changeCount = 0;
        bool hardwareShift = false;
        std::optional<PendingChoice> pendingChoice;
        std::optional<juce::String> loadingStandIn; // standInLoadingForTesting
    };
}
