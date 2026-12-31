#include "interface/SoundCatalog.h"

#include "interface/InterfaceModel.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/Ratings.h"

namespace coolsynth::ui::catalog
{
    using coolsynth::presets::Ratings;
    using Model = coolsynth::ui::InterfaceModel;

    namespace
    {
        const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));
    }

    juce::String Sound::ratingKey() const { return mine() ? Ratings::mineKey(name) : Ratings::factoryKey(room, name); }

    const std::vector<Sound>& factorySounds()
    {
        // each keeps its bank index as its id (K17)
        static const std::vector<Sound> all = []
        {
            std::vector<Sound> out;
            for (int i : coolsynth::presets::factoryShownOrder())
            {
                const auto& p = coolsynth::presets::getFactoryPreset(i);
                Sound s;
                s.id = i;
                s.name = p.name;
                s.room = p.category;
                s.kind = p.kind;
                s.pills = coolsynth::ui::enginePills(i);
                if (SynthAudioProcessor::isCombination(i))
                    s.pills.insert(0, "A+B"); // a sound of both layers (D194), as the list shows it
                out.push_back(std::move(s));
            }
            return out;
        }();
        return all;
    }

    juce::StringArray factoryRooms()
    {
        juce::StringArray out;
        for (const auto& s : factorySounds())
            out.addIfNotAlreadyThere(s.room);
        return out;
    }

    const juce::StringArray& madeWithNames()
    {
        // the engines as InterfaceModel's enginePillsOf names them, in the page's order, and "Filter" for a sound that
        // is a filter ringing on its own (Siren), which the page's list predates
        static const juce::StringArray names { "VA", "FM", "WT", "Sample", "Grain", "Physical", "Chip", "Noise", "Filter" };
        return names;
    }

    juce::String missingOf(const Sound& s)
    {
        return s.mine() ? SynthAudioProcessor::firstNotInstalled(s.instruments) // as a factory sound (TODO 60)
                        : SynthAudioProcessor::missingInstrumentOf(s.id);
    }

    juce::String installHowWords()
    {
        // the installer's tick list on Windows and the Mac, the downloader command on Linux (D565)
       #if JUCE_LINUX
        return "run coolsynth-instruments to download it";
       #else
        return "run the installer again and select it";
       #endif
    }

    const std::vector<FilterList>& filterLists()
    {
        static const std::vector<FilterList> lists {
            { "room", "Room", "All rooms", factoryRooms(), true },
            { "kind", "Kind", "All kinds", coolsynth::presets::soundKinds(), false },
            { "made", "Made with", "Anything", madeWithNames(), false },
        };
        return lists;
    }

    juce::String Filter::chosen(const juce::String& key) const
    {
        return key == "room" ? room : key == "kind" ? kind : key == "made" ? made : juce::String();
    }

    bool Filter::choose(const juce::String& key, const juce::String& value)
    {
        auto* field = key == "room" ? &room : key == "kind" ? &kind : key == "made" ? &made : nullptr;
        if (field == nullptr)
            return false;
        *field = value;
        return true;
    }

    bool passes(const Sound& s, const Filter& f)
    {
        if (f.tab == Tab::sounds && f.room.isNotEmpty() && s.room != f.room)
            return false;
        if (f.kind.isNotEmpty() && s.kind != f.kind)
            return false;
        if (f.made.isNotEmpty() && ! s.pills.contains(f.made))
            return false;
        // the search: Sounds the factory's, My sounds its own (the lead's answer)
        return f.search.isEmpty() || s.name.containsIgnoreCase(f.search);
    }

    int rate(const juce::String& ratingKey, int clicked)
    {
        if (ratingKey.isEmpty())
            return 0;
        const int stars = Ratings::afterClick(Ratings::stars(ratingKey), clicked);
        (void) Ratings::setStars(ratingKey, stars);
        return stars;
    }

    void startAudition(SynthAudioProcessor& synth, int sound, const juce::String& kind)
    {
        synth.stopPhrase();
        synth.keepSoundForPreview();
        synth.getInterfaceModel().loadSoundTargeted(sound);
        synth.playPhrase(kind);
    }

    void showMySoundsFolder()
    {
        const auto folder = coolsynth::presets::MySounds::folder();
        (void) folder.createDirectory();
        (void) folder.startAsProcess(); // the computer's file window on the folder
    }

    int stepRow(int now, int step, int count)
    {
        if (count <= 0)
            return -1;
        if (now < 0)
            return step > 0 ? 0 : count - 1;
        return juce::jlimit(0, count - 1, now + step);
    }

    juce::String TypeAhead::add(juce::juce_wchar c, bool modified)
    {
        if (c < ' ' || modified)
            return {};
        const auto now = juce::Time::getMillisecondCounter();
        if (now - at > 500)
            typed.clear();
        at = now;
        typed += juce::String::charToString(c);
        return typed;
    }

    int TypeAhead::find(int count, int from, const std::function<juce::String(int)>& wordsOf) const
    {
        if (count <= 0 || typed.isEmpty())
            return -1;
        const int start = typed.length() > 1 ? from : from + 1; // a longer search may stay on its row
        for (int n = 0; n < count; ++n)
        {
            const int i = ((start + n) % count + count) % count;
            if (wordsOf(i).startsWithIgnoreCase(typed))
                return i;
        }
        return -1;
    }

    // ---- Browsing ---------------------------------------------------------------------------------------------------

    Browsing::Browsing(SynthAudioProcessor& s) : synth(s)
    {
        // the synth's own audition: the sound in work kept once, the row's sound loaded as a click would load it (whole,
        // or into Load into's layer) with no undo step left behind, its kind's phrase (D390)
        hooks.preview = [this](int sound, const juce::String& kind) { startAudition(synth, sound, kind); };
        hooks.endPreview = [this] { (void) synth.endPreview(); };
        hooks.playPhrase = [this](const juce::String& kind) { synth.playPhrase(kind); };
        hooks.stopPhrase = [this] { synth.stopPhrase(); };
        hooks.phrasePlaying = [this] { return synth.phrasePlaying(); };
    }

    bool Browsing::readMine()
    {
        const auto files = coolsynth::presets::MySounds::list();
        if (files == mineFiles)
            return false;
        mineFiles = files;
        auto& model = synth.getInterfaceModel();
        model.refreshMySounds(); // the model's ids for them: the same folder, the same order (A to Z)
        mineSounds.clear();
        for (int k = 0; k < files.size(); ++k)
        {
            Sound s;
            s.id = Model::mySoundBase + k;
            s.file = files[k];
            s.name = files[k].getFileNameWithoutExtension();
            if (const auto root = juce::parseXML(files[k]))
            {
                s.kind = root->getStringAttribute("kind"); // chunk 1's "kind", empty for a sound saved before kinds
                s.pills = juce::StringArray::fromTokens(root->getStringAttribute("pills"), ",", "");
                s.instruments = SynthAudioProcessor::instrumentsIn(*root); // greyed when one is not installed (TODO 60)
            }
            if (model.soundFillsBothLayers(s.id))
                s.pills.insert(0, "A+B"); // as the page draws a saved sound of both layers
            mineSounds.push_back(std::move(s));
        }
        return true;
    }

    const Sound* Browsing::soundById(int id) const
    {
        if (id < 0)
            return nullptr;
        for (const auto& s : source(Model::soundIsMine(id) ? Tab::mine : Tab::sounds)) // listed in the order shown, not by id
            if (s.id == id)
                return &s;
        return nullptr;
    }

    int Browsing::loadedIn(int layer) const
    {
        const auto& s = synth.soundInWork(layer);
        if (s.mySound != juce::File())
        {
            for (const auto& m : mineSounds)
                if (m.file == s.mySound)
                    return m.id;
            return -1;
        }
        return s.program;
    }

    int Browsing::shownLayer() const { return synth.getInterfaceModel().loadTarget() == 1 ? 1 : 0; }

    juce::String Browsing::marksOf(int id) const
    {
        if (id < 0)
            return {};
        juce::String marks;
        for (int layer = 0; layer < 2; ++layer)
            if (loadedIn(layer) == id)
                marks << (layer == 1 ? "B" : "A");
        return marks;
    }

    bool Browsing::loadsNothingNew(int id) const
    {
        const auto& model = synth.getInterfaceModel();
        if (model.loadTarget() >= 0)
            return id == loadedIn(model.loadTarget());
        if (id != loadedIn(0))
            return false;
        return model.soundFillsBothLayers(id) ? id == loadedIn(1) : model.layerEmpty(1);
    }

    bool Browsing::load(int id)
    {
        (void) endAudition(); // the sound in work back first, so the load keeps it for Undo as any load does (D225)
        if (loadsNothingNew(id))
            return false; // the loaded sound's row: nothing, as in the closed list, so a click never drops an edit (WP14)
        const SynthAudioProcessor::PlayersPick pick(synth, id); // not the audition's end above: that is no pick
        synth.getInterfaceModel().loadSoundTargeted(id); // whole, or into Load into's layer (WP14)
        return true;
    }

    void Browsing::loadInto(int id, int layer)
    {
        const SynthAudioProcessor::PlayersPick pick(synth, id);
        synth.getInterfaceModel().loadSoundInto(id, layer);
    }

    void Browsing::audition(const Sound& s, int loaded)
    {
        if (s.id == previewing)
        {
            (void) endAudition(); // the second ▶: the audition ends, the sound loaded plays again
            return;
        }
        if (phrasePlaying() == s.id)
        {
            if (hooks.stopPhrase)
                hooks.stopPhrase();
            return;
        }
        if (s.id == loaded)
        {
            (void) endAudition(); // another row's audition ends first: the phrase plays on the sound loaded, as it is
            if (hooks.playPhrase)
                hooks.playPhrase(s.kind);
        }
        else if (hooks.preview)
        {
            hooks.preview(s.id, s.kind); // the processor keeps the sound in work once and puts this one in
            previewing = s.id;
        }
        phraseOf = s.id;
    }

    bool Browsing::endAudition()
    {
        if (previewing < 0)
            return false;
        previewing = -1;
        phraseOf = -1;
        if (hooks.endPreview)
            hooks.endPreview();
        return true;
    }

    void Browsing::enter()
    {
        if (previewing >= 0)
            (void) load(previewing); // the row the audition put in: Enter keeps it (D415)
    }

    void Browsing::close()
    {
        // the sound in work back from an audition (D390), and the phrase stopped: closing ends the audition (D425)
        (void) endAudition();
        if (hooks.stopPhrase && hooks.phrasePlaying && hooks.phrasePlaying())
            hooks.stopPhrase();
        phraseOf = -1;
        synth.getInterfaceModel().setLoadTarget(-1); // Load into goes back to Whole (WP14): a layer target never outlives the browser
    }

    int Browsing::phrasePlaying() const
    {
        if (const int picked = synth.previewedPick(); picked >= 0)
            return picked; // Preview's phrase, after a pick here or with ‹ ›
        return hooks.phrasePlaying && hooks.phrasePlaying() ? phraseOf : -1;
    }

    // ---- the row menu -----------------------------------------------------------------------------------------------

    namespace
    {
        constexpr int loadA = 1, loadB = 2, renameRow = 3, deleteRow = 4, showRow = 5, noKind = 99, firstKind = 100;
    }

    menu::Spec rowMenu(const InterfaceModel& model, int sound, const juce::String& name)
    {
        const bool saved = Model::soundIsMine(sound), both = model.soundFillsBothLayers(sound);
        const auto item = [](const juce::String& text, int id, bool enabled)
        {
            menu::Item i;
            i.text = text;
            i.id = id;
            i.enabled = enabled;
            return i;
        };
        menu::Item rule;
        rule.kind = menu::Item::Kind::separator;
        menu::Spec spec;
        spec.head = name;
        menu::Column column;
        // 0.22.0 (D596): a saved sound's kind set here as well as in Save sound; a choice of the bank's kinds and None
        auto kindRow = item("Kind", 0, saved);
        kindRow.choice = true;
        kindRow.name = "kind";
        {
            const auto& kinds = coolsynth::presets::soundKinds();
            const auto now = saved ? model.kindOfSound(sound) : juce::String();
            for (int k = 0; k < kinds.size(); ++k)
            {
                auto one = item(kinds[k], firstKind + k, true);
                one.ticked = kinds[k] == now;
                kindRow.children.push_back(one);
            }
            auto none = item("None", noKind, true);
            none.ticked = now.isEmpty();
            kindRow.children.push_back(none);
        }
        column.items = { item("Load into layer A", loadA, ! both), item("Load into layer B", loadB, ! both), rule,
                         item("Rename" + ellipsis, renameRow, saved), kindRow, item("Delete" + ellipsis, deleteRow, saved), item("Show in folder", showRow, saved) };
        spec.columns.push_back(std::move(column));
        return spec;
    }

    RowPick doRowPick(Browsing& browsing, InterfaceModel& model, int sound, int menuId)
    {
        switch (menuId)
        {
            case loadA:
            case loadB:
                (void) browsing.endAudition();
                browsing.loadInto(sound, menuId - loadA);
                return RowPick::done;
            case renameRow: return RowPick::rename;
            case deleteRow:
                (void) browsing.endAudition();
                return RowPick::remove;
            case showRow:
                model.showSoundInFolder(sound);
                return RowPick::done;
            default:
                if (menuId == noKind || juce::isPositiveAndBelow(menuId - firstKind, coolsynth::presets::soundKinds().size()))
                {
                    // 0.22.0 (D596): Kind ›, written into the file; the list reads its saved sounds again
                    (void) model.setSoundKind(sound, menuId == noKind ? juce::String() : coolsynth::presets::soundKinds()[menuId - firstKind]);
                    browsing.forgetMine();
                    return RowPick::done;
                }
                return RowPick::none; // closed, nothing picked
        }
    }

    // ---- Save sound -------------------------------------------------------------------------------------------------

    SaveStart saveStart(const SynthAudioProcessor& synth)
    {
        SaveStart s;
        // a factory sound's name is not proposed as is: "Supersaw 2" (K7), so the saved sound never passes for it
        s.name = coolsynth::presets::MySounds::proposedName(synth.getPatchName());
        s.kind = synth.soundKind(); // the menu starts on the kind of the sound it is made from (D427)
        s.ownTempo = synth.soundBringsTempo(); // 0.23.0
        s.tempoApplies = synth.canKeepTempoWithSound();
        s.tempo = synth.tempoToKeep();
        return s;
    }

    juce::String ownTempoWords(float tempo)
    {
        return "Own tempo: the sound brings the tempo in use, " + juce::String(tempo, 1) + " BPM, when it loads";
    }

    bool nameTaken(const juce::String& typed)
    {
        const auto name = coolsynth::presets::MySounds::cleanName(typed);
        return name.isNotEmpty() && coolsynth::presets::MySounds::fileFor(name).existsAsFile();
    }

    juce::String binName()
    {
       #if JUCE_MAC
        return "Trash";
       #else
        return "Recycle Bin";
       #endif
    }

    Saved save(SynthAudioProcessor& synth, const juce::String& typed, const juce::String& kind, bool ownTempo, bool replace)
    {
        using coolsynth::presets::MySounds;
        Saved out;
        out.name = MySounds::cleanName(typed); // what Windows forbids taken out, at most 60 letters
        if (out.name.isEmpty())
            return out; // nothing a file may be called: nothing saved, the box stays
        const auto old = MySounds::fileFor(out.name);
        if (replace)
        {
            // Replace: the old sound to the Bin, as Delete does (D425, D429), then saved under its name
            if (old.existsAsFile() && ! MySounds::moveToBin(old))
            {
                out.is = Saved::Is::notMoved;
                out.words = "Could not move \"" + out.name + "\" to the " + binName() + ".";
                return out;
            }
        }
        else if (old.existsAsFile())
        {
            out.is = Saved::Is::replace;
            return out;
        }
        const auto before = synth.soundKind();
        synth.setSoundKind(kind); // the kind it saves with (chunk 1's "kind"): empty for none
        if (synth.canKeepTempoWithSound())
            synth.keepTempoWithSound(ownTempo); // 0.23.0: its own tempo, the one in use, or none
        const auto result = synth.saveMySound(out.name, false);
        if (result == SynthAudioProcessor::SaveResult::saved)
        {
            synth.getInterfaceModel().refreshMySounds();
            out.is = Saved::Is::saved;
            return out;
        }
        synth.setSoundKind(before);
        if (result == SynthAudioProcessor::SaveResult::exists)
        {
            out.is = Saved::Is::replace; // another CoolSynth saved the name meanwhile: the Replace step
            return out;
        }
        out.is = Saved::Is::failed; // WP11's approved notice
        out.words = "Could not save \"" + out.name + "\" to " + MySounds::folder().getFullPathName() + ".";
        return out;
    }
}
