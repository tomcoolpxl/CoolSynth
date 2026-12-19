#include "plugin/panel/SaveSound.h"
#include "plugin/panel/FloatShadow.h"

#include "interface/InterfaceModel.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "presets/BankFile.h"
#include "presets/MySounds.h"

/*
    Layout: the Save sound box of coolsynth-etched-questions-3.html ?q=9 (copied into questions-8 and questions-10), a
    .prefs plate 400 wide: its 1 px edge, padding 16 above, 20 at the sides, 14 under; the head 26 high (the title,
    ArchivoSC bold 14, 0.08 em, and the × cap), 16 under it the first item: its label (.silk in the lettering's ink),
    6 under it the well 26 high across the plate; 16 under that the second item, "Kind" and the menu's well 180 wide
    (PlexMono 11 in the well's amber, its ▾ at the right in the unit's grey); 18 under it the foot's rule, 12 under the
    rule the caps, Save and Cancel at the right, 8 apart. Every edge on a whole pixel (D406): a label's 9.5 and its 6
    make 16 to its control.
    "Name already in use": Rename's line (questions-7.html ?q=3 way A's place): .silk in the dim ink, 7 under the field,
    on its left line. The Replace step: Rename's (way B) in the foot's place: `Replace "<name>"?` in the Delete box's
    lettering (ArchivoSC bold 13, 0.06 em, the lettering's ink) on the foot's left line, Replace and Cancel at the right.
*/
namespace coolsynth::panel
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        // 0.17.0 (WP41): the designer's measures; the head, the wells and the buttons 28 high, the plate 10 round, 16 under
        constexpr float edge = 1.0f, padTop = 16.0f, padSide = 20.0f, padBottom = 16.0f;
        constexpr float headHeight = screen::control, headGap = 16.0f, labelToControl = 16.0f, controlHeight = screen::control, itemGap = 16.0f;
        constexpr float warnGap = 7.0f, warnHeight = 10.0f, footGap = 18.0f, footPad = 12.0f, capGap = screen::tabGap, dropWidth = 180.0f;
        constexpr float contentX = edge + padSide, contentWidth = SaveSound::width - 2.0f * (edge + padSide);

        juce::Font titleFont() { return screen::title(); }
        juce::Font askFont() { return kit::cssFont(kit::Face::labelBold, 12.0f); } // the Replace step's question (Inter 12 SemiBold; the titles 14 since 0.25.0)
        juce::Font dropFont() { return kit::cssFont(kit::Face::mono, 11.0f); }  // his tab row's wells: JetBrains Mono 11

        /** A button's width from Inter (WP41): the words and 12 each side; the × 28 square. */
        float capWidth(const CapButton& b)
        {
            return b.square ? screen::control : b.switchDot ? screen::switchWidth(b.text()) : screen::buttonWidth(b.text());
        }

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        juce::String binName()
        {
           #if JUCE_MAC
            return "Trash";
           #else
            return "Recycle Bin";
           #endif
        }
    }

    // ---- The name's well -----------------------------------------------------------------------------------------

    /** The name (.well with the typing box's look, D394): ArchivoSC bold 12 in the screen's lettering, selected in the
        panel's orange at 50 % with the letters #f1ebde, the caret #f1ebde. Enter saves, Escape cancels. */
    class SaveSound::NameField final : public juce::TextEditor
    {
    public:
        NameField(SaveSound& o, const kit::Skin& skin) : owner(o)
        {
            const auto& p = skin.colours;
            setFont(type::item());
            setIndents(10, 0); // .well: padding 0 10 inside its 1 px edge
            setBorder({});
            setJustification(juce::Justification::centredLeft);
            setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
            setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
            setColour(juce::TextEditor::textColourId, p.screenInk);
            setColour(juce::TextEditor::highlightColourId, juce::Colour(0xffe8742a).withAlpha(0.5f));
            setColour(juce::TextEditor::highlightedTextColourId, p.wellName);
            setColour(juce::CaretComponent::caretColourId, p.wellName);
            setSelectAllWhenFocused(true);
            setTitle("Sound name");
            onReturnKey = [this] { owner.pressSave(); };
            onEscapeKey = [this] { owner.pressCancel(); };
        }

        SaveSound& owner;
    };

    // ---- The Kind menu's well ------------------------------------------------------------------------------------

    /** The menu's well (.well.drop): the kind, or "No kind" before a pick, and its ▾; a click opens the ten kinds (D442:
        "No kind" is only what the well reads). The MCP's click with a choice picks it at once. */
    class SaveSound::KindDrop final : public juce::Component, public Clickable, public Choosable
    {
    public:
        KindDrop(SaveSound& o, const kit::Skin& s) : owner(o), skin(s)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        void click() override
        {
            Menu::Spec spec;
            spec.head = "Kind";
            spec.choice = true;
            spec.mapName = "saveSound.kind.menu";
            Menu::Column column;
            const auto& kinds = coolsynth::presets::soundKinds();
            const auto now = owner.kindShown();
            for (int i = 0; i < kinds.size(); ++i)
            {
                Menu::Item item;
                item.text = kinds[i];
                item.id = i + 1;
                item.ticked = kinds[i] == now;
                column.items.push_back(item);
            }
            spec.columns.push_back(std::move(column));
            juce::Component::SafePointer<SaveSound> safe(&owner);
            Menu::showFor(*this, std::move(spec), [safe](int id)
            {
                if (safe == nullptr)
                    return;
                if (id > 0)
                    safe->chooseKind(coolsynth::presets::soundKinds()[id - 1]);
                if (safe->showing())
                    safe->nameField().grabKeyboardFocus(); // the keys back to the name, so Enter saves
            });
        }

        [[nodiscard]] juce::StringArray choices() const override { return coolsynth::presets::soundKinds(); }

        bool choose(const juce::String& choice, juce::String& said) override
        {
            if (! coolsynth::presets::soundKinds().contains(choice))
            {
                said = "\"" + choice + "\" is not a kind: " + coolsynth::presets::soundKinds().joinIntoString(", ");
                return false;
            }
            owner.chooseKind(choice);
            said = "Kind: " + choice;
            return true;
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        void paint(juce::Graphics& g) override
        {
            // its well is in the plate's kept image; here the kind and the ▾ (.well i: 10 px, at the right, margin-left auto)
            const float middle = static_cast<float>(getHeight()) * 0.5f;
            letterCaps(g, dropFont(), skin.colours.wellInk, owner.kindShown(), 10.0f, middle); // his wells' 10 in (WP41)
            const float arrowWidth = 0.55f * 10.0f; // the ▾'s advance in the drawing's fallback face at 10 px (5.5)
            triangle(g, skin.colours.wellUnit, { static_cast<float>(getWidth()) - 10.0f - arrowWidth * 0.5f, middle }, 10.0f, true);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::comboBox,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

        SaveSound& owner;
        const kit::Skin& skin;
        juce::String shown { "\x01" };
    };

    // ---- The plate -----------------------------------------------------------------------------------------------

    class SaveSound::Plate final : public Section
    {
    public:
        Plate(Context c, SaveSound& o)
            : Section(std::move(c)), owner(o),
              close(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xc3\x97")), false),
              save(skin(), repaints(), "Save", false), cancel(skin(), repaints(), "Cancel", false),
              replace(skin(), repaints(), "Replace", false), ownTempo(skin(), repaints(), "Own tempo", false)
        {
            // 0.23.0 (TODO 25, D235): Own tempo, a switch at the right of the Kind row: on, the sound is saved with the
            // tempo in use and brings it when it loads in the app
            ownTempo.switchDot = true;
            ownTempo.kind = CapButton::Kind::toggle;
            ownTempo.lit = [this] { return keepTempo; };
            ownTempo.onClick = [this] { keepTempo = ! keepTempo; ownTempo.refresh(); remake(); };
            ownTempo.small = true;
            addChildComponent(ownTempo);
            makeSeeThrough();
            close.square = true;
            close.centred = true;
            close.onClick = [this] { owner.hide(); };
            save.onClick = [this] { owner.pressSave(); };
            cancel.onClick = [this] { owner.pressCancel(); };
            replace.onClick = [this] { owner.pressSave(); };
            close.setHelpText("Close" + dot + "click" + dot + "Esc");
            save.setHelpText("Save" + dot + "click" + dot + "Enter");
            cancel.setHelpText("Cancel" + dot + "click" + dot + "Esc");
            field = std::make_unique<NameField>(owner, skin());
            drop = std::make_unique<KindDrop>(owner, skin());
            field->onTextChange = [this] { nameChanged(); };
            warnSpot.setInterceptsMouseClicks(true, false); // its hint line on the pointer
            warnSpot.setMouseClickGrabsKeyboardFocus(false);
            for (auto* b : { &close, &save, &cancel, &replace })
                b->small = true; // 0.13.2: on the box, the designer's small button
            for (auto* b : { &close, &save, &cancel })
                addAndMakeVisible(*b);
            addChildComponent(replace);
            addAndMakeVisible(*field);
            addAndMakeVisible(*drop);
            addChildComponent(warnSpot);
            addChildComponent(askLine);
        }

        /** The name as it would be saved: what Windows forbids taken out, at most 60 letters (MySounds). */
        [[nodiscard]] juce::String cleanName() const { return coolsynth::presets::MySounds::cleanName(field->getText()); }

        void nameChanged()
        {
            const auto name = cleanName();
            field->setHelpText("Sound name: " + field->getText());
            const bool nowTaken = name.isNotEmpty() && coolsynth::presets::MySounds::fileFor(name).existsAsFile();
            // typing again leaves the Replace step: the name is being changed
            if (nowTaken != taken || asking)
            {
                const bool wasAsking = asking;
                taken = nowTaken;
                asking = false;
                layOut();
                owner.resized();
                if (wasAsking && owner.isVisible())
                    owner.nameParts(); // Save back in the map in Replace's place
            }
            warnSpot.setHelpText("Name already in use: " + name);
        }

        void layOut()
        {
            float y = edge + padTop;
            closeArea = { contentX + contentWidth - capWidth(close), y, capWidth(close), headHeight };
            y += headHeight + headGap;
            nameLabelTop = y;
            wellArea = { contentX, y + labelToControl, contentWidth, controlHeight };
            y = wellArea.getBottom();
            if (taken)
            {
                warnTop = y + warnGap;
                y = warnTop + warnHeight;
            }
            y += itemGap;
            kindLabelTop = y;
            dropArea = { contentX, y + labelToControl, dropWidth, controlHeight };
            // 0.23.0: Own tempo on the Kind row's line, at the right edge; only where this build has a sound's tempo
            const bool withTempo = owner.synth.canKeepTempoWithSound();
            ownArea = { contentX + contentWidth - capWidth(ownTempo), dropArea.getY(), capWidth(ownTempo), controlHeight };
            ownTempo.setVisible(withTempo);
            ownTempo.setBounds(whole(ownArea));
            ownTempo.setHelpText("Own tempo: the sound brings the tempo in use, " + juce::String(owner.synth.tempoToKeep(), 1)
                                 + " BPM, when it loads" + dot + "click");
            ruleY = dropArea.getBottom() + footGap;
            const float capsTop = ruleY + 1.0f + footPad;
            cancelArea = { contentX + contentWidth - capWidth(cancel), capsTop, capWidth(cancel), controlHeight };
            const auto& left = asking ? replace : save;
            (asking ? replaceArea : saveArea) = { cancelArea.getX() - capGap - capWidth(left), capsTop, capWidth(left), controlHeight };
            height = capsTop + controlHeight + padBottom + edge;

            close.setBounds(whole(closeArea));
            field->setBounds(whole(wellArea.reduced(1.0f)));
            drop->setBounds(whole(dropArea));
            cancel.setBounds(whole(cancelArea));
            save.setVisible(! asking);
            replace.setVisible(asking);
            if (asking)
            {
                replace.setBounds(whole(replaceArea));
                replace.setHelpText("Replace: old \"" + askedName + "\" to " + binName() + dot + "click" + dot + "Enter");
            }
            else
                save.setBounds(whole(saveArea));
            // the painted lines as text elements (WP12, TODO 56); the question is Replace's description too
            const auto question = asking ? "Replace \"" + askedName + "\"?" : juce::String();
            askLine.say(question);
            askLine.setBounds(whole({ contentX, cancelArea.getY(), juce::jmax(1.0f, replaceArea.getX() - capGap - contentX), controlHeight }));
            replace.setDescription(question);
            warnSpot.say(taken ? "Name already in use" : juce::String());
            if (taken)
                warnSpot.setBounds(whole({ contentX, warnTop, widthOf(type::silk(), "Name already in use"), warnHeight }));
            remake();
        }

        void poll() override
        {
            const auto now = owner.kindShown();
            if (now != drop->shown)
            {
                drop->shown = now;
                drop->setHelpText("Kind: " + now + dot + "click: change");
                repaints().ask(*drop);
            }
        }

        void paintStill(juce::Graphics& g) override
        {
            const auto& p = skin().colours;
            kit::drawFloatingBox(g, skin(), { 0.0f, 0.0f, width, height }, std::nullopt, kit::BoxShadow::none, kit::dialogCorner); // D421; WP41; 0.18.0: the soft shadow a FloatShadow draws behind it
            letter(g, titleFont(), p.ink, "Save sound", contentX, edge + padTop + headHeight * 0.5f);
            close.paintStill(g, closeArea);
            // "Sound name", without a colon (D425), and its well; "Name already in use" under it while the name is taken
            letter(g, type::silk(), p.ink, "Sound name", contentX, nameLabelTop + 4.75f);
            kit::drawWell(g, skin(), wellArea, screen::wellCorner);
            if (taken)
                letter(g, type::silk(), p.dim, "Name already in use", contentX, warnTop + 4.75f);
            letter(g, type::silk(), p.ink, "Kind", contentX, kindLabelTop + 4.75f);
            kit::drawWell(g, skin(), dropArea, screen::wellCorner);
            if (ownTempo.isVisible())
                ownTempo.paintStill(g, ownArea); // 0.23.0
            // the foot: its rule, then Save and Cancel, or the Replace step
            g.setColour(p.line);
            g.fillRect(contentX, ruleY, contentWidth, 1.0f);
            if (asking)
            {
                const float room = replaceArea.getX() - capGap - contentX;
                const auto words = HintLine::fitted("Replace \"" + askedName + "\"?", askFont(), room);
                letterCaps(g, askFont(), p.ink, words, contentX, cancelArea.getCentreY());
                replace.paintStill(g, replaceArea);
            }
            else
                save.paintStill(g, saveArea);
            cancel.paintStill(g, cancelArea);
        }

        SaveSound& owner;
        CapButton close, save, cancel, replace, ownTempo;
        bool keepTempo = false;   // 0.23.0: Own tempo as the switch stands
        juce::Rectangle<float> ownArea;
        std::unique_ptr<NameField> field;
        std::unique_ptr<KindDrop> drop;
        TextLine warnSpot;        // the "Name already in use" line's place, for its hint line and a screen reader (TODO 56)
        TextLine askLine;         // the Replace step's question to a screen reader
        juce::String kind;        // the kind it saves, empty: none
        juce::String askedName;   // the name the Replace step asks about
        bool taken = false, asking = false;
        juce::Rectangle<float> closeArea, wellArea, dropArea, saveArea, replaceArea, cancelArea;
        float nameLabelTop = 0.0f, kindLabelTop = 0.0f, warnTop = 0.0f, ruleY = 0.0f, height = 231.0f;
    };

    // ---- Save sound ----------------------------------------------------------------------------------------------

    SaveSound::SaveSound(Section::Context context, SynthAudioProcessor& s, UiMap& names) : synth(s), map(names)
    {
        setVisible(false);
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);
        plate = std::make_unique<Plate>(std::move(context), *this);
        addChildComponent(*plate);
        plateShadow = std::make_unique<FloatShadow>(plate->skin(), *plate, 12.0f, kit::dialogCorner); // 0.18.0: the menus' soft shadow
    }

    SaveSound::~SaveSound() { unnameParts(); }

    Section& SaveSound::plateSection() noexcept { return *plate; }
    juce::TextEditor& SaveSound::nameField() noexcept { return *plate->field; }
    juce::String SaveSound::nameText() const { return plate->field->getText(); }
    bool SaveSound::nameTaken() const { return plate->taken; }
    bool SaveSound::askingToReplace() const noexcept { return plate->asking; }

    juce::String SaveSound::kindShown() const
    {
        // the sound's kind until another is picked; "No kind" for a sound with none, until one is (D427, D442)
        return plate->kind.isNotEmpty() ? plate->kind : juce::String("No kind");
    }

    void SaveSound::show()
    {
        plate->kind = synth.soundKind(); // the menu starts on the kind of the sound it is made from (D427)
        plate->keepTempo = synth.soundBringsTempo(); // 0.23.0: Own tempo as the sound has it
        plate->ownTempo.refresh();
        plate->asking = false;
        plate->askedName = {};
        // a factory sound's name is not proposed as is: "Supersaw 2" (K7), so the saved sound never passes for it
        plate->field->setText(coolsynth::presets::MySounds::proposedName(synth.getPatchName()), false);
        plate->taken = false;
        plate->nameChanged();
        plate->layOut();
        setVisible(true);
        plate->setVisible(true);
        resized();
        toFront(false);
        plate->poll();
        nameParts();
        plate->field->grabKeyboardFocus();
        plate->field->selectAll(); // the drawing's name, selected
        repaint();
    }

    void SaveSound::hide()
    {
        if (! isVisible())
            return;
        const bool hadKeys = hasKeyboardFocus(true);
        setVisible(false);
        plate->setVisible(false);
        plate->asking = false;
        unnameParts();
        if (hadKeys && actions.takeKeys)
            actions.takeKeys();
    }

    void SaveSound::typeName(const juce::String& name)
    {
        plate->field->setText(name, true); // as typed: the "Name already in use" line follows
    }

    void SaveSound::chooseKind(const juce::String& kind)
    {
        if (! coolsynth::presets::soundKinds().contains(kind))
            return;
        plate->kind = kind;
        plate->poll();
    }

    void SaveSound::pressSave()
    {
        using coolsynth::presets::MySounds;
        if (plate->asking)
        {
            // Replace: the old sound to the Recycle Bin, as Delete does (D425, D429), then saved under its name
            const auto name = plate->askedName;
            const auto old = MySounds::fileFor(name);
            if (old.existsAsFile() && ! MySounds::moveToBin(old))
            {
                if (actions.notice)
                    actions.notice("Could not move \"" + name + "\" to the " + binName() + ".");
                plate->asking = false;
                plate->layOut();
                resized();
                return;
            }
            save(name);
            return;
        }
        const auto name = plate->cleanName();
        if (name.isEmpty())
            return; // nothing a file may be called: nothing saved, the box stays
        if (MySounds::fileFor(name).existsAsFile())
        {
            plate->askedName = name;
            plate->asking = true;
            plate->taken = true;
            plate->layOut();
            resized();
            nameParts();
            return;
        }
        save(name);
    }

    void SaveSound::save(const juce::String& name)
    {
        const auto before = synth.soundKind();
        synth.setSoundKind(plate->kind); // the kind it saves with (chunk 1's "kind"): empty for "No kind"
        if (synth.canKeepTempoWithSound())
            synth.keepTempoWithSound(plate->keepTempo); // 0.23.0: its own tempo, the one in use, or none
        const auto result = synth.saveMySound(name, false);
        if (result == SynthAudioProcessor::SaveResult::saved)
        {
            synth.getInterfaceModel().refreshMySounds();
            hide();
            if (actions.changed)
                actions.changed();
            return;
        }
        synth.setSoundKind(before);
        if (result == SynthAudioProcessor::SaveResult::exists)
        {
            // another CoolSynth saved the name meanwhile: the Replace step
            plate->askedName = name;
            plate->asking = plate->taken = true;
            plate->layOut();
            resized();
            nameParts();
            return;
        }
        if (actions.notice) // WP11's approved notice
            actions.notice("Could not save \"" + name + "\" to " + coolsynth::presets::MySounds::folder().getFullPathName() + ".");
    }

    void SaveSound::pressCancel()
    {
        if (plate->asking)
        {
            // back to the name, to change it
            plate->asking = false;
            plate->layOut();
            resized();
            nameParts();
            plate->field->grabKeyboardFocus();
            return;
        }
        hide();
    }

    bool SaveSound::keyPressed(const juce::KeyPress& key)
    {
        if (! isVisible())
            return false;
        if (key == juce::KeyPress::escapeKey)
        {
            pressCancel();
            return true;
        }
        if (key == juce::KeyPress::returnKey)
        {
            pressSave();
            return true;
        }
        return false;
    }

    void SaveSound::resized()
    {
        // centred in the board, on whole pixels, as Preferences is; the plate's component 12 taller for its shadow
        const float x = std::round((static_cast<float>(getWidth()) - width) * 0.5f);
        const float y = std::round((static_cast<float>(getHeight()) - plate->height) * 0.5f);
        plate->setBounds(whole({ x, y, width, plate->height + 12.0f }));
    }

    void SaveSound::poll()
    {
        if (isVisible())
            plate->poll();
    }

    void SaveSound::remake() { plate->remake(); }

    void SaveSound::paint(juce::Graphics& g)
    {
        g.fillAll(juce::Colours::black.withAlpha(0.5f)); // the window behind, dimmed, as for Preferences
    }

    void SaveSound::mouseDown(const juce::MouseEvent&)
    {
        // a click beside the box does nothing (D425): a half-typed name is not lost
    }

    juce::Rectangle<float> SaveSound::plateArea() const
    {
        return juce::Rectangle<float>(width, plate->height).withPosition(plate->getPosition().toFloat()) + getPosition().toFloat();
    }

    void SaveSound::nameParts()
    {
        unnameParts();
        auto& p = *plate;
        map.add("saveSound", p, [this] { return says(); });
        map.add("saveSound.close", p.close, [] { return juce::String("button, closes with nothing saved"); });
        map.add("saveSound.name", *p.field, [this] { return "text field, \"" + nameText() + "\"" + (nameTaken() ? " (Name already in use)" : ""); });
        map.add("saveSound.kind", *p.drop, [this] { return "menu, " + kindShown() + " (choices: " + coolsynth::presets::soundKinds().joinIntoString(", ") + ")"; });
        if (p.ownTempo.isVisible()) // 0.23.0
            map.add("saveSound.ownTempo", p.ownTempo, [&p] { return juce::String("switch, Own tempo ") + (p.keepTempo ? "on" : "off"); });
        if (p.asking)
            map.add("saveSound.replace", p.replace, [this] { return "button, moves the old \"" + plate->askedName + "\" to the " + binName() + " and saves"; });
        else
            map.add("saveSound.save", p.save, [] { return juce::String("button"); });
        map.add("saveSound.cancel", p.cancel, [this] { return juce::String(askingToReplace() ? "button, back to the name" : "button, closes with nothing saved"); });
        // the painted lines a screen reader hears as text (TODO 56)
        map.add("saveSound.warning", p.warnSpot, [&p] { return "text, " + (p.warnSpot.isVisible() ? "\"" + p.warnSpot.getTitle() + "\"" : juce::String("not shown")); });
        map.add("saveSound.question", p.askLine, [&p] { return "text, " + (p.askLine.isVisible() ? "\"" + p.askLine.getTitle() + "\"" : juce::String("not shown")); });
    }

    void SaveSound::unnameParts()
    {
        auto& p = *plate;
        for (juce::Component* c : { static_cast<juce::Component*>(&p), static_cast<juce::Component*>(&p.close), static_cast<juce::Component*>(p.field.get()),
                                    static_cast<juce::Component*>(p.drop.get()), static_cast<juce::Component*>(&p.save),
                                    static_cast<juce::Component*>(&p.replace), static_cast<juce::Component*>(&p.cancel),
                                    static_cast<juce::Component*>(&p.ownTempo),
                                    static_cast<juce::Component*>(&p.warnSpot), static_cast<juce::Component*>(&p.askLine) })
            if (c != nullptr)
                map.remove(*c);
    }

    juce::String SaveSound::says() const
    {
        juce::String s = "Save sound box: Sound name \"" + nameText() + "\", Kind " + kindShown();
        if (nameTaken())
            s << ", Name already in use";
        if (askingToReplace())
            s << ", asking: Replace \"" << plate->askedName << "\"? (Replace, Cancel)";
        else
            s << " (Save, Cancel)";
        return s;
    }
}
