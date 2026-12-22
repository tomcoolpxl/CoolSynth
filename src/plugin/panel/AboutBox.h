#pragma once

#include <functional>
#include <memory>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

/*
    0.34.0 (D662, TODO 64): the About box. A click on the logo in the title bar opens it under the logo: a small box in
    the panel's small-box look (the floating plate, its soft shadow, the dialogs' 10 corners), "CoolSynth", the version
    the build was made as (coolsynth::build::getVersion, the one version string; the build has no date of its own) and
    a Close button. A click outside it, Escape or Close closes it. In the plugin and the app alike. While it shows its
    parts are in the board's map: about.box, about.version, about.close. Message thread.
*/
namespace coolsynth::panel
{
    class AboutBox final : public juce::Component
    {
    public:
        AboutBox(const kit::Skin&, Repaints&, UiMap&);
        ~AboutBox() override;

        /** Opens it with its plate's top left at `topLeft` (its parent's coordinates); its parts named in the map. */
        void show(juce::Point<float> topLeft);
        /** Closes it, its parts out of the map; nothing when it is closed. */
        void hide();
        [[nodiscard]] bool showing() const noexcept { return isVisible(); }

        /** A press somewhere in the window, at `screen`: outside the plate, the box closes (`except`: a component whose
            press leaves it to its own click, the logo's, which closes and opens it). */
        void pressedAt(juce::Point<int> screen, const juce::Component* on);
        /** The component whose press never closes the box from outside (the logo: its own click toggles it). */
        const juce::Component* except = nullptr;

        /** The version line as shown: "Version 0.34.0". */
        [[nodiscard]] static juce::String versionWords();
        /** The plate, in its parent's coordinates. */
        [[nodiscard]] juce::Rectangle<float> plateArea() const noexcept { return plate + getPosition().toFloat(); }
        /** The Close button, for tests and the MCP. */
        [[nodiscard]] juce::Component& closeButton() noexcept;
        [[nodiscard]] juce::Component& versionLine() noexcept;

        // the measures: the plate 220 wide, its 1 px edge, 16 above and under and 20 at the sides inside it; the title's
        // line 28 (Inter 14 SemiBold), the version's 15 (Inter 11) 4 under it, Close (28 high) 16 under that at the right
        static constexpr float plateWidth = 220.0f, edge = 1.0f, padY = 16.0f, padX = 20.0f, titleHeight = 28.0f, versionGap = 4.0f,
                               versionHeight = 15.0f, closeGap = 16.0f, closeHeight = 28.0f;
        static constexpr float plateHeight = 2.0f * (edge + padY) + titleHeight + versionGap + versionHeight + closeGap + closeHeight;
        /** Room round the plate for its soft shadow (0 8px 24px). */
        static constexpr float shadowRoom = 24.0f;

        void paint(juce::Graphics&) override;
        bool keyPressed(const juce::KeyPress&) override;
        /** Only the plate takes the mouse: a press on its shadow reaches what lies under it (and closes the box). */
        bool hitTest(int x, int y) override { return plate.contains(static_cast<float>(x), static_cast<float>(y)); }
        /** A dialog to a screen reader (WP12), "About CoolSynth". */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return focus::dialogHandler(*this); }

    private:
        class Outside;
        const kit::Skin& skin;
        Repaints& repaints;
        UiMap& map;
        juce::Rectangle<float> plate, closeArea;
        std::unique_ptr<CapButton> close;
        std::unique_ptr<Readout> version;
        std::unique_ptr<Outside> outside;
    };
}
