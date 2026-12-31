#pragma once

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "interface/ControllerSetupCard.h"
#include "interface/ModRoutings.h"
#include "interface/SampleTab.h"
#include "interface/SoundCatalog.h"
#include "synth/v3/LiveTap.h"

class SynthAudioProcessor;

namespace coolsynth::ui
{
    class ComputerKeys;
}

namespace coolsynth::ui::pictureEdit
{
    class Editing;
}

namespace coolsynth::ui::mainKnobs
{
    struct Settings;
    enum class PlayCard;
}

/*
    The link (docs/design/screen.md, "The link"): one general channel between the synth and a web page, so a
    page shows any setting by its id with no C++ per control. Native functions the page calls (link*), and two events
    to it: link.tick (the changed values and topics, one event a tick) and link.structure (the set of settings or the
    chain changed). Everything on the message thread; nothing sent before the page's ready.
*/
namespace coolsynth::screen
{
    class LinkBridge final
    {
    public:
        using Emit = std::function<void(const char* event, const juce::var& payload)>;
        /** A line for the view's log (the web editor's, in the temp folder): each action the page sends,
            with its arguments and its answer or error. */
        std::function<void(const juce::String&)> log;
        /** The outside addresses the page may ask to open (the action outside.open, as About's link): the app's own
            list, so a page can never open any other; the web view itself still opens none (ScreenView's pageAboutToLoad). */
        static bool isOutsideAddress(const juce::String& address);
        /** Opens an address the list allows, true when it opened. Unset: the system's default browser
            (juce::URL::launchInDefaultBrowser), and nothing under the test host (COOLSYNTH_TEST_HOST). The tests set their own. */
        std::function<bool(const juce::String& address)> openOutside;
        /** liveReader: LiveState::readFor's reader, 0 the web editor's (the old panel's), 1 the other one (the default;
            the second window that used it is gone). */
        LinkBridge(SynthAudioProcessor&, Emit emit, int liveReader = 1);
        ~LinkBridge();

        /** The link's native functions added to the browser's options. */
        [[nodiscard]] juce::WebBrowserComponent::Options addTo(juce::WebBrowserComponent::Options) ;

        /** The page said ready: from here events may go. */
        void pageReady();
        /** The page went (a reload): open gestures end, the keys it holds let go, every watch and subscription dropped. */
        void pageGone();
        /** About 60 times a second: the changed values and topics in one link.tick event; four times a second the
            idle words and the structure. One link.tick at a time: none while the page has not said it handled the last
            (tickTaken), except four times a second, so a slow page gets the newest state rather than a queue. */
        void tick();
        /** The page handled the last link.tick (its event linkTaken). */
        void tickTaken() noexcept;
        /** The view showing again after it was hidden or minimised (no ticks meanwhile): the next tick sends every watched
            value and every subscribed topic whole, as at a subscribe, so the page shows the state now. */
        void resume();
        /** link.tick events sent since the last call. */
        int takeTicksSent() noexcept;
        /** The component the page shows in (the web view): a setting's menu opens over it (menu.show), and the host's
            rows come from the editor it lies in. Null: no menu opens. */
        void setMenuPlace(juce::Component* place) { menuPlace = place; }
        /** The view's computer keys (the app's): their velocity in the keys topic, their notes let go when keys.computer
            turns them off. Null: none (a host, the tests). */
        void setComputerKeys(coolsynth::ui::ComputerKeys* keys) { typing = keys; }
        /** The page's linkSubscribe and linkAction (the tests call them too): topics' data by name, an action's answer. */
        juce::var subscribe(const juce::var& names);
        juce::var act(const juce::String& name, const juce::var& args);
        /** The page's linkWatch (a call) and its events linkSet, linkBegin and linkEnd (the tests call them too): a setting's description,
            a value set (in a drag: moved; else a step of its own), a drag's one gesture and undo step begun and ended. */
        juce::var watch(const juce::var& ids);
        void set(const juce::String& id, float normalised);
        /** As set, from the setting's own fraction, not a control's travel (they differ on a spared choice, 1.0). */
        void setFraction(const juce::String& id, float normalised);
        void begin(const juce::String& id);
        void end(const juce::String& id);
        /** The page's linkSetText: words typed on a setting as its own reading; on Volume over its whole travel, the
            boost too ("+6 dB"), one undo step. Its value after. */
        juce::var setText(const juce::String& id, const juce::String& text);

        /** A file drag from the system's file manager over the view (docs/design/screen.md, "Dropping a file"):
            `card` the picture key of the card under the pointer ("pA.g2"; empty: none, or the drag gone, `files`
            empty with it). That card lit while it takes the files (the event link.drop { card }, empty: none lit) and
            the hint line's words as the old panel said them (OwnFiles.h hoverWords). Returns the words. */
        juce::String dropOver(const juce::String& card, const juce::StringArray& files);
        /** Files dropped on `card` (a picture key), the way a choice in the Samples tab loads: copied into your files
            (OwnFiles.h take, on a worker; `here`: at once, for the tests), then loaded into the slot as one undo step
            and levelled in the background (own::load). A card that is no Sample or Grain card, or files none reads,
            are refused with the hint line's words. `done` with the words, on the message thread. */
        void dropFiles(const juce::String& card, const juce::StringArray& files, bool here, std::function<void(const juce::String&)> done = {});

    private:
        /** Volume at a place on its whole travel, 0 to 1 (InterfaceModel::masterPlacesAt): both settings in the gesture
            open (volume.travel's begin), else as one undo step of their own. */
        void moveVolume(float place);
        struct Watched
        {
            float norm = -1.0f;
            float over = -1.0f; // the place of the setting its fader's travel goes on into (Volume's boost)
            juce::String idle, hint, clickHint;
            bool present = false;
            juce::var described; // its description as last sent (watch, link.structure)
        };
        struct Topic
        {
            // frame: each new live record, always sent; tick: read each tick; settings: read in a tick where a watched
            // setting moved, and four times a second (what is drawn from the settings as set); slow: four times a second
            enum class Rate { frame, tick, settings, slow } rate = Rate::slow;
            std::function<juce::var()> read;
            // after the first, only what changed goes: a field that is an object of entries by key (pictures' cards, the
            // scope's env) its entries changed, any other field (a list, a number) whole when it changed, as { patch: true,
            // <field>: { key: entry } or its value, gone: { <field>: [keys] } } (link.js puts them in)
            bool patched = false;
            // a slow topic drawn from the synth's state alone (settings, structure, undo, tempo, the page's actions): read
            // only when that state moved (stateStamp), and every two seconds regardless
            bool stamped = false;
        };
        using Action = std::function<juce::var(const juce::var& args)>;

        juce::var describe(const juce::String& id);
        juce::var valueOf(const juce::String& id, juce::RangedAudioParameter&, bool withIdle);
        /** The hint line for a setting (controlRules::hintLine of settingWords::describe), its name as a served card
            letters it where one did: `drag` a knob's; `click` a page's switch's, what a click does (the choice it goes to)
            in place of the drag's words, empty for a setting that is no choice; `says` the words before the mouse's alone
            (served as says, for a part with mouse words of its own). */
        struct Hints { juce::String drag, click, says; };
        Hints hintsOf(const juce::String& id, juce::RangedAudioParameter&) const;
        /** The same with its idle words read already (InterfaceModel::idleOf's words while it is idle, else empty). */
        Hints hintsOf(const juce::String& id, juce::RangedAudioParameter&, const juce::String& idleWords) const;
        /** A setting's named positions: a choice's, a switch's, a slot value's with option names (InterfaceModel's
            optionCount); 0 for a number. */
        int choiceSteps(const juce::String& id, juce::RangedAudioParameter&) const;
        /** A setting's right-click menu (settingMenu::build), opened as JUCE's PopupMenu over the web view at
            the page's point: { id, x, y, width, height }, x and y in the page's viewport, width and height its size. */
        juce::var showMenu(const juce::var& args);
        /** JUCE's PopupMenu over the web view at the page's point { x, y, width, height } (the page's viewport and its
            size): every menu the page opens. */
        void popupAt(const juce::var& args, juce::Component& place, juce::PopupMenu, std::function<void(int)> picked);
        int menusOpen = 0; // the menus popupAt has open, the page's link.menu
        /** The Matrix's routes (RouteLines.h): the topic routes, a route by its key, its menus. */
        juce::var routeList() const;
        std::optional<coolsynth::ui::RoutingRow> routeOf(const juce::String& key) const;
        juce::var showRouteMenu(const juce::var& args);
        /** The sound browser and Save (SoundCatalog's): the topic browser and its actions. */
        void addBrowser();
        juce::var browserState();
        juce::var browserRows();
        std::vector<int> browserListed() const;
        juce::var showBrowserMenu(const juce::var& args);
        /** MIDI controller setup (ControllerSetupCard's): the topic controller and its actions. */
        void addController();
        juce::var controllerState();
        void openController();
        void closeController();
        /** Preferences, the app's Audio and MIDI, a layer's menu, Clear layer and Add files (docs/design/screen.md,
            "Preferences and About" and the sections after it): the topics prefs and audio and their actions. */
        void addPrefs();
        juce::var prefsState() const;
        juce::var audioState() const;
        juce::var layerMenuOf(const juce::String& letter, const juce::String& pick);
        /** The browser topic's Samples tab (interface/SampleTab.h): its rows read again, and their
            fields added to `into`. */
        void readSampleRows();
        void addSamplesTab(juce::DynamicObject& into);
        [[nodiscard]] const coolsynth::samples::Choice* sampleById(int id);
        [[nodiscard]] bool appKeys() const;
        /** A notice on the page's hint line, as the old panel's: the event link.notice { words, ms }, ms 0
            standing until the next, empty words none; one that offers Undo stands undoNotice::milliseconds. */
        void notice(const juce::String& words, int milliseconds);
        /** Each typed slot's type ("pA.g1" -> its index), what link.structure compares. */
        std::map<juce::String, int> slotTypes() const;
        void addTopics();
        void addActions();

        juce::var chain() const;
        juce::var meters() const;
        juce::var scope() const;
        /** The scope's stage lens fields (docs/design/screen.md, "The stage lens") added to `into`: the trace, the
            stage before, the stages of the layer shown, the chosen one, the lock, the note and the amp envelope. */
        void addLens(juce::DynamicObject& into) const;
        /** The eight knobs as the pinned row has them: the topic pinned. */
        juce::var pinned() const;
        juce::var keys() const;
        juce::var arp() const;
        /** The layer the arp plays and draws: 1 when it plays B alone, else 0. */
        int arpLayer() const;
        juce::var chord() const;
        juce::var arpPattern() const;
        juce::var modulators() const;
        /** A modulation from `source` on setting `id` in `layer`, as the old rack's drop made it: +25 %
            or -25 % by the room above the value, one undo step; the row made, or none where the source cannot reach it. */
        std::optional<coolsynth::ui::RoutingRow> addRoute(int layer, int source, const juce::String& id);
        /** The slot menu of a slot ("pA.g1", "f2"), and a row of it picked by its word
            (interface/SlotMenu.h): slot.menu and slot.do. */
        juce::var slotMenu(const juce::String& slot, const juce::String& pick);
        bool tempoSettable() const;
        juce::var describeSlot(const juce::String& slot);
        juce::var layerLane() const;
        juce::var playLane(coolsynth::ui::mainKnobs::PlayCard) const;
        juce::var pictures() const;
        struct PictureCache;
        std::unique_ptr<PictureCache> pictureCache; // pictures()'s cards as last drawn, and what they were drawn from
        /** A Sample or Grain card's recording as its small picture reads it (the old card's): the player's file or a
            library instrument read on the screens' worker (`waiting` until it is), else the factory's sample; its
            outline and, for a Grain, the seconds a grain at C4 takes through it (0: the factory's). Nothing for another
            card. `sample` and `style` are the card's Sample and Style in their units. */
        struct RecordingRead
        {
            std::vector<float> outline;
            double grainSeconds = 0.0;
            bool waiting = false;
        };
        RecordingRead recordingRead(const juce::String& key, int kind, const juce::String& type, int sample, int style) const;
        mutable std::shared_ptr<void> recordingReads; // keeps the screens' worker once a card's recording was asked for
        /** A picture's handles as the topic pictures serves them (pictureEdit::Editing's, with each one's words for the
            hint line, made as a setting's are); `cardLine` the card's own line in its box. */
        juce::var handlesOf(const juce::String& key, const juce::Path& cardLine = {}) const;
        /** A patched topic's data in entries by "<field>/<key>", each the entry's own var. */
        static std::map<juce::String, juce::var> entriesOf(const juce::var& data);
        juce::Array<juce::var> cardItems(const coolsynth::ui::mainKnobs::Settings&) const;
        juce::var settingItem(const juce::String& id, const juce::String& name, const juce::String& lettered, bool main,
                              const juce::String& control) const;

        SynthAudioProcessor& synth;
        Emit emit;
        int reader = 1;
        bool ready = false;
        bool tickOut = false; // a link.tick sent and not yet handled by the page (tickTaken)
        std::map<juce::String, Watched> watched;
        struct Served
        {
            juce::String name;
            bool chooser = false;
        };
        mutable std::map<juce::String, Served> servedSettings; // the settings the cards served, by id: their name and chooser
        std::set<juce::String> gestures;          // ids with a drag begun and not ended
        std::set<int> pageNotes;                  // keys the page holds down
        std::map<juce::String, Topic> topics;
        std::map<juce::String, juce::var> subscribed; // name -> a copy of the data last sent
        std::map<juce::String, std::map<juce::String, juce::var>> sentEntries; // a patched topic's entries last sent
        // editing on the pictures (interface/PictureEdit.h): its drags, resets and wheel; a picture action makes what is
        // drawn from the settings read again with the next tick (the settings it moves may be watched by none)
        std::unique_ptr<coolsynth::ui::pictureEdit::Editing> editing;
        bool drawnDue = false;
        std::map<juce::String, Action> actions;
        coolsynth::synth::v3::LiveFrame frame {}; // the newest live record
        bool frameNew = false, frameAny = false;
        int lastNote = -1;              // the newest note the scope heard, kept while it rings out and after
        int scopeLayer = -1;            // the layer in view scope.show named, -1 none yet (the view's)
        bool scopeLocked = false;       // the page's padlock, as scope.show said it
        struct LensStages
        {
            int madeAt = -1;                     // stateSerial when made: made again when the state moved
            std::array<juce::var, 2> stages;     // per layer: its chips, the master's, the output, as the chain topic's
            std::array<juce::var, 2> envelope;   // per layer: the amp envelope's times and sustain
        };
        mutable LensStages lensStages;
        // the chain topic's chips quiet since (seconds), by card: a stage under levels::silentDb while its notes play
        mutable std::map<juce::String, double> quietSince;
        /** The Mods lane's tiles kept per layer until the next load (sources::tilesOf), as the old panel's strip kept its own:
            a routing gone, or added by modulator.show. */
        // the structure as last told: the slots' types and the synth's structure epoch (a load, a layer copied or emptied)
        std::map<juce::String, int> typesSeen;
        std::uint32_t structureSeen = 0;
        double lastSlow = 0.0;
        std::uint32_t loadsSeen = 0; // the synth's loads as last seen (loadsMade): one since reads everything at the next tick
        /** What the slow topics, the idle words and the hints are drawn from, in a few counters: the settings' epoch, the
            structure, the interface model, undo, loads, the controller setup, the tempos, the page's actions, the
            recordings read (a Sample card's instrument or file ready after its load: its picture at once). */
        std::array<double, 11> stateStamp() const;
        std::array<double, 11> stampSeen {};
        double lastFullSlow = 0.0;   // the last slow tick that read everything (each two seconds at least)
        int stateSerial = 0;         // rises with each slow tick whose state moved
        /** The topic live (the knobs' live dots): the value in use of each watched setting something moves, where it
            differs from the value set. The settings looked at (a route's or a built-in connection's target, or one the
            record carries a value in use of its own for) worked out again when the state moved or the watched set grew
            or shrank. */
        juce::var liveDots();
        std::vector<juce::String> liveCandidates;
        int liveCandidatesAt = -1;
        std::size_t liveCandidatesOf = 0;
        int actionsDone = 0;         // the page's actions, counted (an action may change what a slow topic reads)
        int ticksSent = 0;
        int learnToken = 0; // the page's MIDI learn listening (settingMenu::midiLearn), 0 none
        juce::Component::SafePointer<juce::Component> menuPlace;
        // the sound browser
        coolsynth::ui::catalog::Browsing browsing { synth };
        coolsynth::ui::catalog::Filter browserFilter;
        coolsynth::ui::catalog::TypeAhead browserTyping;
        bool browserOpen = false;
        juce::var browserAsk;                 // Rename… or Delete… picked in a row's menu: shown on the page
        int mineSerial = 0;                   // counts the saved sounds read again
        juce::String rowsStamp;               // what the rows were made from
        juce::var rowsMade;
        std::map<int, juce::String> missingSeen; // a row's instrument not installed, read once while open
        // the Samples tab
        bool samplesTab = false;
        juce::String sampleSource = coolsynth::samples::sources[0], sampleFamily;
        coolsynth::ui::sampleTab::Ids sampleIds;
        std::vector<std::pair<int, coolsynth::samples::Choice>> sampleRows; // the rows listed, by id
        juce::String samplesStamp;          // what they were read from
        int samplesRead = 0;                // counts the changes to the files and Recent
        // the browser opened from a Sample or Grain card's sample (D442), none from the sound's name; what its slot
        // played then, which the foot's Undo puts back (none: it was empty)
        std::optional<coolsynth::samples::SlotRef> forCard;
        std::optional<coolsynth::samples::Choice> cardBefore;
        void becomeCards(coolsynth::samples::SlotRef);
        [[nodiscard]] juce::String undoWords() const;
        [[nodiscard]] juce::String lockWords() const;
        juce::var showSampleMenu(const juce::var&, const coolsynth::samples::Choice&);
        coolsynth::ui::ComputerKeys* typing = nullptr;
        // MIDI controller setup
        coolsynth::ui::controllerCard::GuidedSetup guided { synth };
        bool controllerOpen = false, askReset = false, askLearned = false;
        int presetChosen = -1;                // the ready setup the list shows, -1 none
        // a learned row's Learn listening (the old panel's row): its id, its learn's token, what was heard so far
        juce::String rowLearnId, rowLearnHeard;
        int rowLearnToken = 0;
        void learnRow(const juce::String& id);
        void stopRowLearn();
        // a file drag over the view: the card lit, the hint line's words last said and when (kept up while it hovers)
        juce::String dropLit, dropSaid;
        double dropSaidAt = 0.0;
        std::shared_ptr<bool> alive = std::make_shared<bool>(true); // an open menu's choice comes back only while the bridge lives
    };
}
