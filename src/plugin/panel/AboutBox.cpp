#include "plugin/panel/AboutBox.h"

#include "interface/Preferences.h"
#include "ui/kit/Draw.h"

namespace coolsynth::panel
{
    namespace
    {
        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }
    }

    /** Every press in the app while the box shows (the Desktop's mouse listener): one outside the plate closes it. */
    class AboutBox::Outside final : public juce::MouseListener
    {
    public:
        explicit Outside(AboutBox& b) : box(b) {}
        void mouseDown(const juce::MouseEvent& e) override { box.pressedAt(e.getScreenPosition(), e.eventComponent); }

    private:
        AboutBox& box;
    };

    AboutBox::AboutBox(const kit::Skin& s, Repaints& r, UiMap& names) : skin(s), repaints(r), map(names)
    {
        setVisible(false);
        setTitle("About CoolSynth");
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);
        close = std::make_unique<CapButton>(skin, repaints, "Close", false);
        close->small = true; // on the box, the designer's small button (0.13.2)
        close->centred = true;
        close->onClick = [this] { hide(); };
        addAndMakeVisible(*close);
        version = std::make_unique<Readout>(repaints, [] { return versionWords(); }, [this](juce::Graphics& g, const juce::String& t)
        {
            letter(g, screen::sentence(), skin.colours.ink, t, 0.0f, versionHeight * 0.5f, static_cast<float>(version->getWidth()));
        });
        addAndMakeVisible(*version);
        outside = std::make_unique<Outside>(*this);
        // the plate inside the component, the shadow's room round it
        plate = { shadowRoom, shadowRoom, plateWidth, plateHeight };
        const float closeWidth = screen::buttonWidth("Close");
        closeArea = { plate.getRight() - edge - padX - closeWidth, plate.getBottom() - edge - padY - closeHeight, closeWidth, closeHeight };
        close->setBounds(whole(closeArea));
        const float textX = plate.getX() + edge + padX;
        version->setBounds(whole({ textX, plate.getY() + edge + padY + titleHeight + versionGap, plateWidth - 2.0f * (edge + padX), versionHeight }));
        setSize(static_cast<int>(plate.getRight() + shadowRoom), static_cast<int>(plate.getBottom() + shadowRoom + 8.0f));
    }

    AboutBox::~AboutBox()
    {
        juce::Desktop::getInstance().removeGlobalMouseListener(outside.get());
        map.remove(*this);
        map.remove(*close);
        map.remove(*version);
    }

    juce::String AboutBox::versionWords() { return coolsynth::ui::prefs::versionWords(); }

    juce::Component& AboutBox::closeButton() noexcept { return *close; }
    juce::Component& AboutBox::versionLine() noexcept { return *version; }

    void AboutBox::show(juce::Point<float> topLeft)
    {
        setTopLeftPosition((topLeft - plate.getPosition()).roundToInt());
        if (isVisible())
            return;
        setVisible(true);
        toFront(false);
        version->refresh();
        map.add("about.box", *this, [] { return "dialog, About CoolSynth: CoolSynth, " + versionWords() + " (a click outside it, Escape or about.close closes it)"; });
        map.add("about.version", *version, [this] { return "text, " + version->text() + " (the build's version; the build has no date of its own)"; });
        map.add("about.close", *close, [] { return juce::String("button, Close, closes the About box"); });
        juce::Desktop::getInstance().addGlobalMouseListener(outside.get());
        if (isShowing())
            grabKeyboardFocus(); // Escape closes it
        repaints.ask(*this);
    }

    void AboutBox::hide()
    {
        if (! isVisible())
            return;
        juce::Desktop::getInstance().removeGlobalMouseListener(outside.get());
        setVisible(false);
        map.remove(*this);
        map.remove(*close);
        map.remove(*version);
    }

    void AboutBox::pressedAt(juce::Point<int> screen, const juce::Component* on)
    {
        if (! isVisible())
            return;
        for (auto* at = on; at != nullptr; at = at->getParentComponent())
            if (at == except)
                return; // the logo's own click toggles it
        if (! plate.contains(getLocalPoint(nullptr, screen).toFloat()))
            hide();
    }

    bool AboutBox::keyPressed(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::escapeKey)
        {
            hide();
            return true;
        }
        return false;
    }

    void AboutBox::paint(juce::Graphics& g)
    {
        // the panel's small box (kit::drawFloatingBox, Preferences' and the controller card's plate): its ground, the
        // soft shadow, its edge, the dialogs' 10 corners
        const auto& p = skin.colours;
        kit::drawFloatingBox(g, skin, plate, std::nullopt, kit::BoxShadow::soft, kit::dialogCorner);
        kit::noteDrawn("about", plate, "About CoolSynth");
        letter(g, screen::title(), p.ink, "CoolSynth", plate.getX() + edge + padX, plate.getY() + edge + padY + titleHeight * 0.5f);
        close->paintStill(g, closeArea);
    }
}
