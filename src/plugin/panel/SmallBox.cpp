#include "plugin/panel/SmallBox.h"

#include <cmath>

/*
    Measures, coolsynth-etched-questions-7.html (.rbox, the same in questions-3.html): a plate with its 1 px edge,
    padding 10 above and below and 12 at the sides, its parts 8 apart on one middle. The well (.rbox .well): 26 high,
    10 inside its 1 px edge at each side, the name in ArchivoSC bold 12 at 0.03 em in the screens' ink (--scrink), selected
    in the panel's orange at 50 % with the letters #f1ebde and a 1 px caret after it. The caps (.cap2): 26 high, 11 inside
    their edge. The Delete box's and the Replace step's words (.rbox .big): ArchivoSC bold 13 at 0.06 em in the lettering's
    ink, 8 of margin before the caps' gap of 8. "Name already in use" (.silk, line height 1: 9.5) in the second row, on
    the well's left line, 7 under the first (.rbox.taken).
*/
namespace coolsynth::panel
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String warnWords("Name already in use"); // WP10 chunk 6 (D427), printed on the approved drawing
        constexpr float warnHeight = 9.5f;                    // .silk's line, line height 1

        juce::Font wellFont() { return kit::cssFont(kit::Face::labelBold, 12.0f, 0.03f); } // .rbox .well
        juce::Font bigFont() { return kit::cssFont(kit::Face::labelBold, 12.0f); }  // the Delete box's name: Inter 12 SemiBold (WP41)
        float capWidth(const juce::String& text) { return screen::buttonWidth(text); } // WP41: from Inter, 12 each side

        juce::String binWords()
        {
           #if JUCE_MAC
            return "Trash";
           #else
            return "Recycle Bin";
           #endif
        }
    }

    /** The Rename well's text field: Enter renames, Escape cancels (D425). */
    class SmallBox::Field final : public juce::TextEditor
    {
    public:
        explicit Field(SmallBox& o) : owner(o) {}

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (key == juce::KeyPress::escapeKey)
            {
                owner.cancel();
                return true;
            }
            if (key == juce::KeyPress::returnKey)
            {
                owner.takeMainAction();
                return true;
            }
            return juce::TextEditor::keyPressed(key);
        }

        SmallBox& owner;
    };

    /** A part of the box in the board's map that is not a control: the plate, the "Name already in use" line, the
        sound's name or the Replace question. A line of words is a text element to a screen reader (WP12, TODO 56),
        named by its title; the plate is left out of the tree. */
    class SmallBox::Spot final : public juce::Component
    {
    public:
        Spot(bool mouse, bool words) : isWords(words)
        {
            setInterceptsMouseClicks(mouse, false); // the line takes the mouse for its hint only
            setMouseClickGrabsKeyboardFocus(false);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            if (! isWords)
                return createIgnoredAccessibilityHandler(*this);
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
        }

    private:
        const bool isWords;
    };

    SmallBox::SmallBox(const kit::Skin& s, Repaints& r, UiMap& names) : skin(s), repaints(r), map(names)
    {
        setVisible(false);
        setOpaque(false);
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);

        text = std::make_unique<Field>(*this);
        auto& f = *text;
        const auto& p = skin.colours;
        f.setFont(wellFont());
        f.setIndents(10, 0); // the well's padding inside its edge
        f.setBorder({});
        f.setJustification(juce::Justification::centredLeft);
        f.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        f.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        f.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        f.setColour(juce::TextEditor::textColourId, p.screenInk);
        f.setColour(juce::TextEditor::highlightColourId, juce::Colour(232, 116, 42).withAlpha(0.5f)); // the panel's orange at 50 %
        f.setColour(juce::TextEditor::highlightedTextColourId, juce::Colour(0xfff1ebde));
        f.setColour(juce::CaretComponent::caretColourId, juce::Colour(0xfff1ebde));
        f.setSelectAllWhenFocused(false);
        f.setTitle("Sound name");
        f.onTextChange = [this]
        {
            layOut();
            repaint();
        };
        addChildComponent(f);

        main = std::make_unique<CapButton>(skin, repaints, "Rename", false);
        cancelCap = std::make_unique<CapButton>(skin, repaints, "Cancel", false);
        main->onClick = [this] { takeMainAction(); };
        cancelCap->onClick = [this] { cancel(); };
        cancelCap->setHelpText("Cancel" + dot + "click" + dot + "Esc");
        main->small = cancelCap->small = true; // 0.13.2: on the box, the designer's small button
        addChildComponent(*main);
        addChildComponent(*cancelCap);

        plateSpot = std::make_unique<Spot>(false, false);
        warnSpot = std::make_unique<Spot>(true, true);
        nameSpot = std::make_unique<Spot>(false, true);
        addChildComponent(*plateSpot);
        addChildComponent(*warnSpot);
        addChildComponent(*nameSpot);
    }

    SmallBox::~SmallBox()
    {
        unnameParts();
    }

    juce::TextEditor& SmallBox::field() noexcept { return *text; }

    juce::String SmallBox::typed() const { return text->getText().trim(); }

    juce::String SmallBox::subjectWord() const
    {
        const auto subject = renameActions.subject.isNotEmpty() ? renameActions.subject : juce::String("sound");
        return subject.substring(0, 1).toUpperCase() + subject.substring(1);
    }

    juce::String SmallBox::warning() const { return shownMode == Mode::rename && warnShown ? warnWords : juce::String(); }

    void SmallBox::showRename(const juce::String& name, juce::Rectangle<float> over, Rename actions)
    {
        placedAt.reset();
        soundName = name;
        renameActions = std::move(actions);
        removeAction = nullptr;
        text->setInputRestrictions(juce::jmax(0, renameActions.maxLength));
        text->setTitle(subjectWord() + " name"); // WP12: "Sound name", "Macro name"
        text->setText(name, false);
        open(Mode::rename, over);
        // the name selected, the caret after it (questions-3.html?q=7 way B)
        text->grabKeyboardFocus();
        text->setHighlightedRegion({ 0, text->getTotalNumChars() });
    }

    void SmallBox::showRenameAt(const juce::String& name, juce::Point<float> topLeft, Rename actions)
    {
        showRename(name, {}, std::move(actions));
        placedAt = topLeft; // under its row in the browser (questions-3.html ?q=7), its Replace step there too
        layOut();
        repaint();
    }

    void SmallBox::showDelete(const juce::String& name, juce::Rectangle<float> over, std::function<void()> remove)
    {
        placedAt.reset();
        soundName = name;
        removeAction = std::move(remove);
        renameActions = {};
        open(Mode::remove, over);
        grabKeyboardFocus();
    }

    void SmallBox::open(Mode m, juce::Rectangle<float> over)
    {
        if (auto* parent = getParentComponent())
            setBounds(parent->getLocalBounds());
        shownMode = m;
        centreOn = over;
        layOut();
        setVisible(true);
        toFront(false);
        repaint();
    }

    void SmallBox::placeAgain()
    {
        if (! isVisible())
            return;
        if (auto* parent = getParentComponent())
            setBounds(parent->getLocalBounds());
        layOut();
    }

    void SmallBox::layOut()
    {
        // the parts in the box's own measures, then the box centred on the list (D427): its middle on the list's
        const bool renaming = shownMode == Mode::rename;
        if (renaming)
            warnShown = renameActions.taken && renameActions.taken(typed());
        juce::String mainWords = renaming ? "Rename" : shownMode == Mode::replace ? "Replace" : "Delete";
        if (main->text() != mainWords)
            main->setText(mainWords);
        if (const auto title = mainWords + " " + subjectWord().toLowerCase(); title != getTitle()) // WP12: "Rename sound", "Rename macro"
            setTitle(title);
        const float mainWidth = capWidth(mainWords), cancelWidth = capWidth("Cancel");
        const float x0 = edge + padX, y0 = edge + padY;
        float x = x0, w = 0.0f, h = edge + padY + rowHeight + padY + edge;
        if (renaming)
        {
            // the well as wide as the name typed, with its padding and its caret (1 after the name, 1 wide)
            const float wellWidth = std::ceil(1.0f + 10.0f + widthOf(wellFont(), text->getText()) + 2.0f + 10.0f + 1.0f);
            well = { x, y0, wellWidth, rowHeight };
            x += wellWidth + gap;
            if (warnShown)
            {
                nameLine = { x0, y0 + rowHeight + warnGap, widthOf(type::silk(), warnWords), warnHeight };
                h = std::ceil(nameLine.getBottom() + padY + edge);
            }
        }
        else
        {
            const auto words = shownMode == Mode::replace ? "Replace \"" + replacing + "\"?" : soundName;
            nameLine = { x, y0, widthOf(bigFont(), words), rowHeight };
            x += nameLine.getWidth() + nameGap;
        }
        const juce::Rectangle<float> mainArea { x, y0, mainWidth, rowHeight };
        x += mainWidth + gap;
        const juce::Rectangle<float> cancelArea { x, y0, cancelWidth, rowHeight };
        x += cancelWidth;
        w = std::ceil(juce::jmax(x, renaming && warnShown ? nameLine.getRight() : 0.0f) + padX + edge);

        if (placedAt.has_value())
        {
            // its top left given (the browser's Rename, under its row), kept inside the board
            plate = { placedAt->x, juce::jmin(placedAt->y, static_cast<float>(getHeight()) - 1.0f - h), w, h };
        }
        else
        {
            const auto middle = centreOn.getCentre();
            plate = { std::round(middle.x - w * 0.5f), std::round(middle.y - h * 0.5f), w, h };
        }
        const auto at = plate.getPosition();
        const auto whole = [](juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); };
        main->setBounds(whole(mainArea + at));
        cancelCap->setBounds(whole(cancelArea + at));
        main->setVisible(true);
        cancelCap->setVisible(true);
        text->setVisible(renaming);
        if (renaming)
            text->setBounds(whole((well + at).reduced(1.0f)));
        warnSpot->setVisible(renaming && warnShown);
        warnSpot->setTitle(warnWords);
        if (renaming && warnShown)
            warnSpot->setBounds(whole(nameLine + at));
        // the sound's name (Delete) or the question (Replace) as a text element (WP12, TODO 56)
        nameSpot->setVisible(! renaming);
        if (! renaming)
        {
            nameSpot->setTitle(shownMode == Mode::replace ? "Replace \"" + replacing + "\"?" : soundName);
            nameSpot->setBounds(whole(nameLine + at));
        }
        plateSpot->setBounds(whole(plate));
        plateSpot->setVisible(true);

        // the words on the hint line (WP11's list for packages 9 and 10)
        text->setHelpText(subjectWord() + " name: " + typed()
                          + (renaming && renameActions.allowEmpty && typed().isEmpty() ? dot + "empty: its plain name back" : juce::String()));
        warnSpot->setHelpText(warnWords + ": " + typed());
        if (renaming)
            main->setHelpText("Rename" + dot + "click" + dot + "Enter");
        else if (shownMode == Mode::replace)
            main->setHelpText("Replace: old \"" + replacing + "\" to " + binWords() + dot + "click" + dot + "Enter");
        else
            main->setHelpText("Delete: move to " + binWords() + dot + "click" + dot + "Enter");
        nameParts();
    }

    void SmallBox::nameParts()
    {
        unnameParts();
        if (shownMode == Mode::none)
            return;
        if (shownMode == Mode::rename)
        {
            map.add("rename", *plateSpot, [this]
            {
                return "small box, Rename " + subjectWord().toLowerCase() + " \"" + soundName + "\": the field reads \"" + typed() + "\""
                       + (warnShown ? ", Name already in use" : juce::String())
                       + (renameActions.allowEmpty ? " (empty: its plain name back)" : juce::String())
                       + (renameActions.maxLength > 0 ? " (at most " + juce::String(renameActions.maxLength) + " characters)" : juce::String());
            });
            map.add("rename.field", *text, [this] { return "text field, \"" + text->getText() + "\" (click with a choice types a new name)"; });
            map.add("rename.Rename", *main, [this]
            {
                return "button, renames \"" + soundName + "\" to \"" + typed() + "\"" + (warnShown ? " (the name is in use: it asks Replace first)" : juce::String());
            });
            map.add("rename.Cancel", *cancelCap, [] { return juce::String("button, closes the box, nothing renamed"); });
            map.add("rename." + warnWords, *warnSpot, [this] { return "words, " + juce::String(warnShown ? "shown" : "not shown"); });
        }
        else if (shownMode == Mode::replace)
        {
            map.add("replace", *plateSpot, [this] { return "small box, Replace \"" + replacing + "\"?"; });
            map.add("replace.Replace", *main, [this]
            {
                return "button, the old \"" + replacing + "\" to the " + binWords() + ", then \"" + soundName + "\" renamed to it";
            });
            map.add("replace.Cancel", *cancelCap, [] { return juce::String("button, closes the box, nothing renamed"); });
            map.add("replace.question", *nameSpot, [this] { return "text, \"" + nameSpot->getTitle() + "\""; });
        }
        else
        {
            map.add("delete", *plateSpot, [this] { return "small box, Delete \"" + soundName + "\""; });
            map.add("delete.Delete", *main, [this] { return "button, moves \"" + soundName + "\" to the " + binWords(); });
            map.add("delete.Cancel", *cancelCap, [] { return juce::String("button, closes the box, nothing deleted"); });
            map.add("delete.name", *nameSpot, [this] { return "text, \"" + nameSpot->getTitle() + "\""; });
        }
    }

    void SmallBox::unnameParts()
    {
        for (auto* c : { static_cast<juce::Component*>(plateSpot.get()), static_cast<juce::Component*>(text.get()),
                         static_cast<juce::Component*>(main.get()), static_cast<juce::Component*>(cancelCap.get()),
                         static_cast<juce::Component*>(warnSpot.get()), static_cast<juce::Component*>(nameSpot.get()) })
            if (c != nullptr)
                map.remove(*c);
    }

    void SmallBox::takeMainAction()
    {
        if (shownMode == Mode::rename)
        {
            const auto name = typed();
            if (name.isEmpty() && ! renameActions.allowEmpty)
                return; // nothing to rename to: the box stays
            if (renameActions.taken && renameActions.taken(name))
            {
                // the second step in the same place (D427, questions-7.html?q=3 way B)
                replacing = name;
                shownMode = Mode::replace;
                layOut();
                grabKeyboardFocus();
                repaint();
                return;
            }
            const auto act = renameActions.rename;
            close();
            if (act)
                act(name, false);
        }
        else if (shownMode == Mode::replace)
        {
            const auto act = renameActions.rename;
            const auto name = replacing;
            close();
            if (act)
                act(name, true);
        }
        else if (shownMode == Mode::remove)
        {
            const auto act = removeAction;
            close();
            if (act)
                act();
        }
        if (changed)
            changed();
    }

    void SmallBox::cancel()
    {
        if (! isVisible())
            return;
        close();
        if (changed)
            changed();
    }

    void SmallBox::close()
    {
        unnameParts();
        shownMode = Mode::none;
        warnShown = false;
        const bool hadKeys = hasKeyboardFocus(true);
        setVisible(false);
        if (hadKeys && takeKeys)
            takeKeys(); // the keys back to the editor, not to the search field (Board::mouseDown)
    }

    void SmallBox::mouseDown(const juce::MouseEvent& e)
    {
        // beside the box: the Delete box cancels, Rename and its Replace step ignore it, as they hold typed text (D425)
        if (! plate.contains(e.position) && shownMode == Mode::remove)
            cancel();
    }

    bool SmallBox::keyPressed(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::escapeKey)
            cancel();
        else if (key == juce::KeyPress::returnKey)
            takeMainAction();
        return true; // an open box takes every key
    }

    void SmallBox::paint(juce::Graphics& g)
    {
        if (shownMode == Mode::none)
            return;
        const auto& p = skin.colours;
        kit::drawFloatingBox(g, skin, plate, std::nullopt, kit::BoxShadow::soft); // D421; 0.18.0: the menus' soft shadow
        const auto at = plate.getPosition();
        if (shownMode == Mode::rename)
        {
            kit::drawWell(g, skin, well + at, screen::wellCorner);
            if (warnShown)
                letterCaps(g, type::silk(), p.dim, warnWords, nameLine.getX() + at.x, nameLine.getCentreY() + at.y);
        }
        else
        {
            const auto words = shownMode == Mode::replace ? "Replace \"" + replacing + "\"?" : soundName;
            letterCaps(g, bigFont(), p.ink, words, nameLine.getX() + at.x, nameLine.getCentreY() + at.y);
        }
        main->paintStill(g, main->getBounds().toFloat());
        cancelCap->paintStill(g, cancelCap->getBounds().toFloat());
    }
}
