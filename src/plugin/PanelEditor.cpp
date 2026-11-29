#include "PanelEditor.h"

#include "SynthAudioProcessor.h"
#include "interface/InterfaceModel.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Trace.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SoundList.h"
#include "presets/MySounds.h"
#include "synth/v3/AudioWorkers.h"
#include "ui/controls/Knob.h"
#include "BuildInfo.h"
#include <BinaryData.h>

namespace
{
    using coolsynth::ui::InterfaceModel;
    using coolsynth::ui::Tint;

    // The old panel's dark colours (D143), kept for the Prefs and controller cards, which this package leaves as they are.
    namespace colours
    {
        const juce::Colour background { 0xff131619 };
        const juce::Colour panel { 0xff1e2226 };
        const juce::Colour panelEdge { 0xff2f353b };
        const juce::Colour knob { 0xff2b3036 };
        const juce::Colour knobEdge { 0xff3e454d };
        const juce::Colour ink { 0xffe4e8ec };
        const juce::Colour muted { 0xff9aa3ac };
        const juce::Colour print { 0xff8d959e };
    }

    juce::Font sans(float size, bool bold = false)
    {
        return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font mono(float size, bool bold = false)
    {
        return juce::Font(juce::FontOptions("Consolas", size, bold ? juce::Font::bold : juce::Font::plain));
    }
}

// ---- Prefs: a dialog card over the panel (D197) -------------------------------------------------------

namespace
{
    /** Prefs as a dialog in the panel's own style: what was a menu (D174) laid out in sections, each choice a row of
        buttons with a line saying what it does. Over the dimmed panel; x, Escape or a click beside it closes it. */
    class PrefsCard final : public juce::Component
    {
    public:
        explicit PrefsCard(SynthAudioProcessor& s) : synth(s)
        {
            setVisible(false);
            setWantsKeyboardFocus(true);
            auto style = [](juce::TextButton& b, bool toggle)
            {
                b.setColour(juce::TextButton::buttonColourId, colours::knob);
                b.setColour(juce::TextButton::buttonOnColourId, colours::ink);
                b.setColour(juce::TextButton::textColourOffId, colours::ink);
                b.setColour(juce::TextButton::textColourOnId, colours::background);
                b.setClickingTogglesState(false);
                if (toggle)
                    b.setConnectedEdges(0);
            };
            for (auto* b : { &close, &save, &audio, &controller })
                style(*b, false);
            controller.setButtonText(juce::String(juce::CharPointer_UTF8("Controller setup\xe2\x80\xa6")));
            controller.onClick = [this]
            {
                hide();
                if (onController)
                    onController();
            };
            close.setButtonText(juce::String(juce::CharPointer_UTF8("\xc3\x97")));
            close.onClick = [this] { hide(); };
            save.setButtonText(juce::String(juce::CharPointer_UTF8("Save sound\xe2\x80\xa6")));
            save.onClick = [this]
            {
                hide();
                if (auto* parent = getParentComponent())
                    PanelEditor::askToSaveSound(synth, *parent);
            };
            audio.setButtonText(juce::String(juce::CharPointer_UTF8("Audio and MIDI settings\xe2\x80\xa6")));
            audio.onClick = [this]
            {
                // the settings open in a window of their own; Preferences stays open behind them (D199)
                if (synth.showAudioSettings)
                    synth.showAudioSettings();
            };
            for (auto* b : { &reset, &resetYes, &resetNo })
                style(*b, false);
            reset.setButtonText(juce::String(juce::CharPointer_UTF8("Reset the sound\xe2\x80\xa6")));
            reset.onClick = [this] { confirming = true; layOutReset(); repaint(); };
            resetYes.setButtonText("Reset");
            resetYes.onClick = [this]
            {
                confirming = false;
                synth.resetSound();
                if (onReset)
                    onReset();
                hide();
            };
            resetNo.setButtonText("Cancel");
            resetNo.onClick = [this] { confirming = false; layOutReset(); repaint(); };
            const char* multiNames[] { "Auto", "Off" };
            for (int i = 0; i < 2; ++i)
            {
                auto& b = multi[static_cast<std::size_t>(i)];
                style(b, true);
                b.setButtonText(multiNames[i]);
                b.onClick = [this, i] { synth.chooseMultiCore(i == 0); refresh(); };
                b.setConnectedEdges(i == 0 ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
            }
            // Claude's way into the app (D225): only the app sets the hooks, so the plugin never shows this row.
            const char* mcpNames[] { "Off", "On" };
            for (int i = 0; i < 2; ++i)
            {
                auto& b = mcp[static_cast<std::size_t>(i)];
                style(b, true);
                b.setButtonText(mcpNames[i]);
                b.onClick = [this, i]
                {
                    if (synth.chooseMcpServer)
                        synth.chooseMcpServer(i == 1);
                    refresh();
                };
                b.setConnectedEdges(i == 0 ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
                addChildComponent(b);
            }
            const char* curveNames[] { "Soft", "Normal", "Hard" };
            for (int i = 0; i < 3; ++i)
            {
                auto& b = curve[static_cast<std::size_t>(i)];
                style(b, true);
                b.setButtonText(curveNames[i]);
                b.onClick = [this, i] { synth.chooseVelocityCurve(i); refresh(); };
                b.setConnectedEdges(i == 0 ? juce::Button::ConnectedOnRight
                                           : (i == 2 ? juce::Button::ConnectedOnLeft : juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight));
            }
            // The player's keyboard size, for the line over the screen's keys (D218): MIDI never says it.
            const auto& sizes = coolsynth::midi::ControllerSetup::keyboardSizes;
            for (std::size_t i = 0; i < keySize.size(); ++i)
            {
                auto& b = keySize[i];
                style(b, true);
                b.setButtonText(sizes[i] == 0 ? juce::String("None") : juce::String(sizes[i]));
                b.onClick = [this, size = sizes[i]]
                {
                    coolsynth::midi::ControllerSetup::instance().setKeyboardKeys(size);
                    refresh();
                    if (auto* panel = getParentComponent())
                        panel->repaint(); // the line over the screen's keys
                };
                b.setConnectedEdges(i == 0 ? juce::Button::ConnectedOnRight
                                           : (i + 1 == keySize.size() ? juce::Button::ConnectedOnLeft
                                                                      : juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight));
                addAndMakeVisible(b);
            }
            // The new panel's theme and its value marks (D375, WP04)
            const char* themeNames[] { "Graphite", "Silver" };
            const char* marksNames[] { "On", "Off" };
            for (int i = 0; i < 2; ++i)
            {
                auto& t = theme[static_cast<std::size_t>(i)];
                style(t, true);
                t.setButtonText(themeNames[i]);
                t.onClick = [this, i] { if (onTheme) onTheme(i); refresh(); };
                t.setConnectedEdges(i == 0 ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
                addAndMakeVisible(t);
                auto& m = marks[static_cast<std::size_t>(i)];
                style(m, true);
                m.setButtonText(marksNames[i]);
                m.onClick = [this, i] { if (onValueMarks) onValueMarks(i == 0); refresh(); };
                m.setConnectedEdges(i == 0 ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
                addAndMakeVisible(m);
            }
            for (auto* c : std::initializer_list<juce::Component*> { &close, &save, &audio, &controller, &multi[0], &multi[1], &curve[0], &curve[1],
                                                                     &curve[2], &reset, &resetYes, &resetNo })
                addAndMakeVisible(*c);
        }

        void show()
        {
            audio.setVisible(static_cast<bool>(synth.showAudioSettings)); // the app sets its hook after the panel is built
            for (auto& b : mcp)
                b.setVisible(static_cast<bool>(synth.chooseMcpServer));
            confirming = false;
            layOutReset();
            resized();
            refresh();
            setVisible(true);
            toFront(true);
            grabKeyboardFocus();
            if (onShown)
                onShown(true);
        }

        void hide()
        {
            setVisible(false);
            confirming = false;
            if (onShown)
                onShown(false);
        }

        /** Its buttons in the board's map while it shows (WP04: the MCP's read_screen and click reach them), out of it
            when it hides. Save sound, Audio and MIDI, Reset and the MCP's own On and Off are left out: they open
            windows or cut the MCP's own connection. */
        void nameIn(coolsynth::panel::UiMap& names, bool shown)
        {
            std::vector<std::pair<juce::String, juce::Button*>> all { { "prefs.close", &close }, { "prefs.controller", &controller } };
            const auto& sizes = coolsynth::midi::ControllerSetup::keyboardSizes;
            for (std::size_t i = 0; i < keySize.size(); ++i)
                all.push_back({ "prefs.keyboard." + (sizes[i] == 0 ? juce::String("none") : juce::String(sizes[i])), &keySize[i] });
            all.push_back({ "prefs.multicore.auto", &multi[0] });
            all.push_back({ "prefs.multicore.off", &multi[1] });
            all.push_back({ "prefs.velocity.soft", &curve[0] });
            all.push_back({ "prefs.velocity.normal", &curve[1] });
            all.push_back({ "prefs.velocity.hard", &curve[2] });
            all.push_back({ "prefs.theme.graphite", &theme[0] });
            all.push_back({ "prefs.theme.silver", &theme[1] });
            all.push_back({ "prefs.valueMarks.on", &marks[0] });
            all.push_back({ "prefs.valueMarks.off", &marks[1] });
            for (auto& [name, button] : all)
            {
                names.remove(*button);
                if (shown)
                    names.add(name, *button, [b = button]
                    {
                        return "button, " + b->getButtonText() + (b->getToggleState() ? juce::String(" (chosen)") : juce::String());
                    });
            }
        }

        std::function<void(bool)> onShown; // shown or hidden: the editor names its buttons in the map, or takes them out
        std::function<void()> onReset; // the panel goes back to Home, layer A
        std::function<void()> onController; // the controller setup's card (D211)
        std::function<void(int)> onTheme;          // 0 graphite, 1 silver (WP04)
        std::function<void(bool)> onValueMarks;    // the value marks on knobs (WP04)

        /** The card's own height, from its rows: the panel draws it smaller when the window is not that high. */
        [[nodiscard]] int naturalHeight() const
        {
            const bool withMcp = static_cast<bool>(synth.chooseMcpServer);
            const int gap = withMcp ? 10 : 14;
            return (synth.showAudioSettings ? 622 : 562) + (withMcp ? 60 - 8 * (14 - gap) : 0) + 2 * (16 + 30 + gap);
        }

        void layOutReset()
        {
            reset.setVisible(! confirming);
            resetYes.setVisible(confirming);
            resetNo.setVisible(confirming);
        }

        /** The choices as they are, and the computer's last second (the panel calls this on every frame). */
        void refresh()
        {
            if (! isVisible())
                return;
            multi[0].setToggleState(synth.multiCore(), juce::dontSendNotification);
            multi[1].setToggleState(! synth.multiCore(), juce::dontSendNotification);
            for (int i = 0; i < 3; ++i)
                curve[static_cast<std::size_t>(i)].setToggleState(synth.velocityCurve() == i, juce::dontSendNotification);
            const bool mcpOn = synth.mcpServerOn && synth.mcpServerOn();
            for (int i = 0; i < 2; ++i)
            {
                theme[static_cast<std::size_t>(i)].setToggleState(synth.panelTheme() == i, juce::dontSendNotification);
                marks[static_cast<std::size_t>(i)].setToggleState(synth.panelValueMarks() == (i == 0), juce::dontSendNotification);
            }
            mcp[0].setToggleState(! mcpOn, juce::dontSendNotification);
            mcp[1].setToggleState(mcpOn, juce::dontSendNotification);
            const int keys = coolsynth::midi::ControllerSetup::instance().keyboardKeys();
            for (std::size_t i = 0; i < keySize.size(); ++i)
                keySize[i].setToggleState(coolsynth::midi::ControllerSetup::keyboardSizes[i] == keys, juce::dontSendNotification);
            repaint();
        }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (key == juce::KeyPress::escapeKey)
            {
                hide();
                return true;
            }
            return false;
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (! cardArea.contains(e.getPosition()))
                hide(); // a click beside the card
        }

        void resized() override
        {
            const bool withMcp = static_cast<bool>(synth.chooseMcpServer);
            // With the MCP row (the app's only) the rows sit a little closer, so the card still fits the panel.
            const int gap = withMcp ? 10 : 14;
            cardArea = juce::Rectangle<int>(480, naturalHeight())
                           .withCentre(getLocalBounds().getCentre());
            auto r = cardArea.reduced(28, 22);
            auto head = r.removeFromTop(30);
            close.setBounds(head.removeFromRight(30));
            iconArea = head.removeFromLeft(30);
            head.removeFromLeft(10);
            versionArea = head.removeFromRight(120).withTrimmedRight(8);
            titleArea = head;
            r.removeFromTop(14);
            auto section = [&](juce::Rectangle<int>& label, int height)
            {
                label = r.removeFromTop(16);
                auto row = r.removeFromTop(height);
                r.removeFromTop(gap);
                return row;
            };
            save.setBounds(section(soundLabel, 30).withWidth(170));
            if (synth.showAudioSettings)
                audio.setBounds(section(audioLabel, 30).withWidth(250));
            auto controllerRow = section(controllerLabel, 30);
            controller.setBounds(controllerRow.removeFromLeft(190));
            controllerText = controllerRow.withTrimmedLeft(12);
            auto keysRow = section(keysLabel, 48);
            auto keyButtons = keysRow.removeFromTop(30);
            for (auto& b : keySize)
                b.setBounds(keyButtons.removeFromLeft(64));
            keysText = keysRow;
            auto multiRow = section(multiLabel, 48);
            auto buttons = multiRow.removeFromTop(30);
            for (auto& b : multi)
                b.setBounds(buttons.removeFromLeft(90));
            multiText = multiRow;
            auto curveRow = section(curveLabel, 48);
            buttons = curveRow.removeFromTop(30);
            for (auto& b : curve)
                b.setBounds(buttons.removeFromLeft(90));
            curveText = curveRow;
            // GAP (WP04 question): where the two new rows go in the card, and the words beside them; after the
            // velocity curve, with no line of words
            auto themeRow = section(themeLabel, 30);
            for (auto& b : theme)
                b.setBounds(themeRow.removeFromLeft(90));
            auto marksRow = section(marksLabel, 30);
            for (auto& b : marks)
                b.setBounds(marksRow.removeFromLeft(70));
            if (withMcp)
            {
                auto mcpRow = section(mcpLabel, 30);
                for (auto& b : mcp)
                    b.setBounds(mcpRow.removeFromLeft(70));
                mcpText = mcpRow.withTrimmedLeft(12);
            }
            auto resetRow = section(resetLabel, 30);
            reset.setBounds(resetRow.withWidth(170));
            resetYes.setBounds(resetRow.removeFromLeft(90));
            resetRow.removeFromLeft(8);
            resetNo.setBounds(resetRow.removeFromLeft(90));
            resetText = resetRow.withTrimmedLeft(12);
            computerLabel = r.removeFromTop(16);
            computerText = r.removeFromTop(40);
        }

        void paint(juce::Graphics& g) override
        {
            g.fillAll(juce::Colours::black.withAlpha(0.55f)); // the panel behind, dimmed
            const auto card = cardArea.toFloat();
            g.setColour(colours::panel);
            g.fillRoundedRectangle(card, 14.0f);
            g.setColour(colours::panelEdge.brighter(0.2f));
            g.drawRoundedRectangle(card.reduced(0.5f), 14.0f, 1.0f);

            g.drawImage(icon, iconArea.toFloat(), juce::RectanglePlacement::centred);
            g.setColour(colours::ink);
            g.setFont(sans(20.0f, true));
            g.drawText("Preferences", titleArea, juce::Justification::centredLeft);
            // Which CoolSynth this is, small and faint: the build's own version (CMakeLists.txt), never typed in here.
            g.setColour(colours::print.withAlpha(0.6f));
            g.setFont(sans(11.0f));
            g.drawText("CoolSynth " + coolsynth::build::getVersion(), versionArea, juce::Justification::centredRight);

            auto label = [&](juce::Rectangle<int> area, const juce::String& text)
            {
                g.setColour(colours::print);
                g.setFont(mono(10.0f, true));
                g.drawText(text, area, juce::Justification::centredLeft);
            };
            label(soundLabel, "SOUND");
            if (synth.showAudioSettings)
                label(audioLabel, "AUDIO AND MIDI");
            label(controllerLabel, "CONTROLLER");
            {
                const auto& setup = coolsynth::midi::ControllerSetup::instance();
                using Origin = coolsynth::midi::ControllerSetup::Origin;
                g.setColour(colours::muted);
                g.setFont(sans(12.0f));
                g.drawFittedText(setup.origin() == Origin::none ? juce::String("Nothing set up yet.")
                                     : (setup.origin() == Origin::found ? setup.map().name + ", set up by itself." : juce::String("Your own setup.")),
                                 controllerText, juce::Justification::centredLeft, 2);
            }
            label(keysLabel, "YOUR KEYBOARD");
            {
                const int keys = coolsynth::midi::ControllerSetup::instance().keyboardKeys();
                g.setColour(colours::muted);
                g.setFont(sans(12.5f));
                g.drawText(synth.getInterfaceModel().hardwareConnected() ? juce::String("Your MiniLab 3 needs no setting here: 25 keys.")
                               : (keys == 0 ? juce::String("No line over the screen's keys.")
                                            : "The line over the screen's keys shows your " + juce::String(keys) + " keys."),
                           keysText, juce::Justification::centredLeft);
            }
            label(multiLabel, "MULTI-CORE");
            label(curveLabel, "VELOCITY CURVE");
            label(themeLabel, "THEME");
            label(marksLabel, "VALUE MARKS ON KNOBS");
            label(resetLabel, "RESET");
            if (synth.chooseMcpServer)
            {
                label(mcpLabel, "CLAUDE (MCP)");
                g.setColour(colours::muted);
                g.setFont(sans(12.0f));
                g.drawFittedText(synth.mcpServerStatus ? synth.mcpServerStatus() : juce::String(), mcpText, juce::Justification::centredLeft, 2);
            }
            if (confirming)
            {
                g.setColour(colours::muted);
                g.setFont(sans(12.0f));
                g.drawFittedText(juce::String(SynthAudioProcessor::startSoundName) + " on layer A, layer B empty, faders at the top. Sure?", resetText,
                                 juce::Justification::centredLeft, 2);
            }
            label(computerLabel, "THIS COMPUTER, THE LAST SECOND");

            g.setColour(colours::muted);
            g.setFont(sans(12.5f));
            g.drawText(synth.multiCore() ? "Sounds that overlap play on several cores."
                                         : "Everything on the audio thread.", multiText, juce::Justification::centredLeft);
            const int c = synth.velocityCurve();
            g.drawText(c == SynthAudioProcessor::softCurve ? "A light touch plays loud."
                           : (c == SynthAudioProcessor::hardCurve ? "Loud takes a firm touch." : "As played."),
                       curveText, juce::Justification::centredLeft);

            const auto& workers = coolsynth::synth::v3::AudioWorkers::instance();
            g.setColour(colours::muted);
            g.setFont(mono(11.0f));
            auto lines = computerText;
            g.drawText(PanelEditor::cpuSummary(synth), lines.removeFromTop(18), juce::Justification::centredLeft);
            g.drawText(workers.cpu().describe() + ", " + juce::String(workers.workerCount())
                           + (workers.workerCount() == 1 ? " helper" : " helpers"),
                       lines.removeFromTop(18), juce::Justification::centredLeft);
        }

    private:
        SynthAudioProcessor& synth;
        juce::TextButton close, save, audio, controller, reset, resetYes, resetNo;
        bool confirming = false; // Reset asks first, in the card (D199)
        std::array<juce::TextButton, 2> multi;
        std::array<juce::TextButton, 3> curve;
        std::array<juce::TextButton, 2> mcp;
        std::array<juce::TextButton, 2> theme, marks;
        juce::Rectangle<int> themeLabel, marksLabel;
        juce::Rectangle<int> mcpLabel, mcpText;
        std::array<juce::TextButton, coolsynth::midi::ControllerSetup::keyboardSizes.size()> keySize;
        juce::Rectangle<int> cardArea, titleArea, iconArea, versionArea, soundLabel, audioLabel, controllerLabel, multiLabel, curveLabel,
                             resetLabel, computerLabel, controllerText, multiText, curveText, resetText, computerText, keysLabel, keysText;
        const juce::Image icon = smallIcon();

        /** CoolSynth's icon (resources/icon) at 64 px, halved step by step from 512 so its thin lines stay smooth;
            drawn at 30 it stays sharp on a screen scaled up to 200%. */
        static juce::Image smallIcon()
        {
            auto image = juce::ImageCache::getFromMemory(BinaryData::coolsynthicon512_png, BinaryData::coolsynthicon512_pngSize);
            while (image.isValid() && image.getWidth() > 64)
                image = image.rescaled(image.getWidth() / 2, image.getHeight() / 2, juce::Graphics::highResamplingQuality);
            return image;
        }
    };
}
// ---- Controller: the guided setup (D211) ----------------------------------------------------------------

namespace
{
    namespace cm = coolsynth::midi;

    /** The controller setup as a card over the dimmed panel, like Prefs (D211): which setup is in use, the ready
        setups of the controllers CoolSynth knows, and the setup step by step, which asks for each of the panel's
        places in turn and listens for the control moved. Every control heard is saved at once, for this computer. */
    class ControllerCard final : public juce::Component, private juce::Timer
    {
    public:
        explicit ControllerCard(SynthAudioProcessor& s) : synth(s)
        {
            setVisible(false);
            setWantsKeyboardFocus(true);
            for (auto* b : { &close, &use, &start, &forgetAll, &forgetYes, &forgetNo, &previous, &skip, &done, &driverOn, &driverOff })
            {
                b->setColour(juce::TextButton::buttonColourId, colours::knob);
                b->setColour(juce::TextButton::buttonOnColourId, colours::ink);
                b->setColour(juce::TextButton::textColourOffId, colours::ink);
                b->setColour(juce::TextButton::textColourOnId, colours::background);
                addAndMakeVisible(*b);
            }
            close.setButtonText(juce::String(juce::CharPointer_UTF8("\xc3\x97")));
            close.onClick = [this] { hide(); };
            // The MiniLab driver on or off (D211): off, the MiniLab is a controller like any other.
            driverOn.setButtonText("On");
            driverOff.setButtonText("Off");
            driverOn.setConnectedEdges(juce::Button::ConnectedOnRight);
            driverOff.setConnectedEdges(juce::Button::ConnectedOnLeft);
            driverOn.onClick = [this] { cm::ControllerSetup::instance().setMiniLabDriverOn(true); layOut(); };
            driverOff.onClick = [this] { cm::ControllerSetup::instance().setMiniLabDriverOn(false); layOut(); };
            int id = 0;
            for (const auto& p : cm::readyProfiles())
                profiles.addItem(p.name, ++id);
            profiles.setColour(juce::ComboBox::backgroundColourId, colours::knob);
            profiles.setColour(juce::ComboBox::textColourId, colours::ink);
            profiles.setColour(juce::ComboBox::outlineColourId, colours::knobEdge);
            profiles.setColour(juce::ComboBox::arrowColourId, colours::muted);
            profiles.setTextWhenNothingSelected("Choose a controller");
            profiles.onChange = [this] { repaint(); };
            addAndMakeVisible(profiles);
            use.setButtonText("Use");
            use.onClick = [this] { useProfile(); };
            start.setButtonText(juce::String(juce::CharPointer_UTF8("Set up step by step\xe2\x80\xa6")));
            start.onClick = [this] { beginSteps(); };
            forgetAll.setButtonText(juce::String(juce::CharPointer_UTF8("Forget all\xe2\x80\xa6")));
            forgetAll.onClick = [this] { confirming = true; layOut(); };
            forgetYes.setButtonText("Forget");
            forgetYes.onClick = [this]
            {
                confirming = false;
                cm::ControllerSetup::instance().setMap({});
                layOut();
            };
            forgetNo.setButtonText("Cancel");
            forgetNo.onClick = [this] { confirming = false; layOut(); };
            previous.setButtonText("Back");
            previous.onClick = [this] { goToStep(step - 1); };
            skip.setButtonText("Skip");
            skip.onClick = [this] { goToStep(step + 1); };
            done.setButtonText("Done");
            done.onClick = [this] { endSteps(); };
        }

        ~ControllerCard() override { listenNoMore(); }

        void show()
        {
            confirming = false;
            stepping = false;
            const auto& setup = cm::ControllerSetup::instance();
            if (const auto* p = cm::readyProfile(setup.map().profileId))
                profiles.setText(p->name, juce::dontSendNotification);
            layOut();
            setVisible(true);
            toFront(true);
            grabKeyboardFocus();
            startTimerHz(10);
            if (onShown)
                onShown(true);
        }

        void hide()
        {
            listenNoMore();
            stepping = false;
            confirming = false;
            stopTimer();
            setVisible(false);
            if (onShown)
                onShown(false);
        }

        /** Its close button in the board's map while it shows (WP04); the rest of it learns from a controller and
            switches the MiniLab's driver, which a tool should not do. */
        void nameIn(coolsynth::panel::UiMap& names, bool shown)
        {
            names.remove(close);
            if (shown)
                names.add("controller.close", close, [] { return juce::String("button, closes the controller setup"); });
        }

        std::function<void(bool)> onShown;

        void startSteps() { beginSteps(); }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (key == juce::KeyPress::escapeKey)
            {
                if (stepping)
                    endSteps();
                else
                    hide();
                return true;
            }
            return false;
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (! cardArea.contains(e.getPosition()) && ! stepping)
                hide(); // a click beside the card (not while a step listens: a click is too easy then)
        }

        void resized() override { layOut(); }

        void paint(juce::Graphics& g) override
        {
            g.fillAll(juce::Colours::black.withAlpha(0.55f));
            const auto card = cardArea.toFloat();
            g.setColour(colours::panel);
            g.fillRoundedRectangle(card, 14.0f);
            g.setColour(colours::panelEdge.brighter(0.2f));
            g.drawRoundedRectangle(card.reduced(0.5f), 14.0f, 1.0f);
            g.setColour(colours::ink);
            g.setFont(sans(20.0f, true));
            g.drawText("Controller", titleArea, juce::Justification::centredLeft);

            auto label = [&g](juce::Rectangle<int> area, const juce::String& text)
            {
                g.setColour(colours::print);
                g.setFont(mono(10.0f, true));
                g.drawText(text, area, juce::Justification::centredLeft);
            };
            auto words = [&g](juce::Rectangle<int> area, const juce::String& text, juce::Colour colour, float size = 12.5f, int lines = 2)
            {
                g.setColour(colour);
                g.setFont(sans(size));
                g.drawFittedText(text, area, juce::Justification::topLeft, lines, 1.0f);
            };

            if (stepping)
            {
                const auto place = steps[static_cast<std::size_t>(step)];
                label(stepLabel, "STEP " + juce::String(step + 1) + " OF " + juce::String(static_cast<int>(steps.size())));
                g.setColour(colours::ink);
                g.setFont(sans(24.0f, true));
                g.drawText(cm::placeName(place), placeArea, juce::Justification::centredLeft);
                words(instructionArea, instruction(place), colours::muted, 13.5f, 4);
                const auto* link = cm::ControllerSetup::instance().map().linkOf(place);
                words(nowArea, "Now: " + (link != nullptr ? link->control.describe() + ", " + cm::encodingName(link->encoding)
                                                         : juce::String("nothing")), colours::muted);
                words(heardArea, heard.isNotEmpty() ? heard : juce::String(juce::CharPointer_UTF8("Listening for your controller\xe2\x80\xa6")),
                      coolsynth::ui::tintColour(Tint::home).withAlpha(heard.isNotEmpty() ? 1.0f : 0.6f), 13.5f, 2);
                return;
            }

            label(statusLabel, "IN USE");
            words(statusText, status(), colours::ink, 13.0f, 3);
            label(driverLabel, "MINILAB 3 DRIVER");
            words(driverText, cm::ControllerSetup::instance().miniLabDriverOn()
                                  ? "CoolSynth uses a MiniLab 3's screen, pads and knobs."
                                  : "A MiniLab 3 works like any other keyboard.",
                  colours::muted);
            label(readyLabel, "KNOWN CONTROLLERS");
            if (const auto* p = chosenProfile())
                words(readyText, p->note, colours::muted);
            else
                words(readyText, "If your keyboard is in this list, choose it and click Use.", colours::muted);
            label(stepsLabel, "STEP BY STEP");
            words(stepsText, "Asks for the main knob, the knobs, faders and pads, and Shift, one at a time; skip any your "
                             "keyboard lacks.", colours::muted);
            label(learnLabel, "ONE AT A TIME");
            words(learnText, "Right-click a knob, fader or pad on the panel to learn just that one, or to tie a knob to one "
                             "setting on every page.", colours::muted);
            label(forgetLabel, "FORGET");
            if (confirming)
                words(forgetText, "Every control linked, on this computer. Sure?", colours::muted);
        }

    private:
        SynthAudioProcessor& synth;
        juce::TextButton close, use, start, forgetAll, forgetYes, forgetNo, previous, skip, done, driverOn, driverOff;
        juce::Rectangle<int> driverLabel, driverText;
        juce::ComboBox profiles;
        bool confirming = false;
        bool stepping = false;
        bool listening = false;
        int learnToken = 0; // the learning this card started (review of D211)
        bool waitingForOther = false; // another window took the learning over: listen again once it is done
        int step = 0;
        std::vector<cm::Place> steps;
        juce::String heard; // what the step heard, or how to go on
        juce::uint32 advanceAt = 0;
        juce::Rectangle<int> cardArea, titleArea, statusLabel, statusText, readyLabel, readyText, stepsLabel, stepsText,
                             learnLabel, learnText, forgetLabel, forgetText, stepLabel, placeArea, instructionArea, nowArea, heardArea;

        const cm::ReadyProfile* chosenProfile() const
        {
            const int index = profiles.getSelectedItemIndex();
            const auto& all = cm::readyProfiles();
            return index >= 0 && index < static_cast<int>(all.size()) ? &all[static_cast<std::size_t>(index)] : nullptr;
        }

        juce::String status() const
        {
            const auto& setup = cm::ControllerSetup::instance();
            const auto& map = setup.map();
            juce::String text;
            const int controls = static_cast<int>(map.places.size() + map.settings.size());
            const auto count = juce::String(controls) + (controls == 1 ? " control" : " controls");
            switch (setup.origin())
            {
                case cm::ControllerSetup::Origin::found:
                    text = map.name + ": set up by itself, because it is plugged in.";
                    break;
                case cm::ControllerSetup::Origin::saved:
                    text = "Your own setup: " + count + " linked.";
                    break;
                case cm::ControllerSetup::Origin::none:
                default:
                    text = "Nothing set up: your keys play, but your knobs and pads do not move CoolSynth's panel.";
                    break;
            }
            text += " The app and the plugin share it, in every project.";
            if (synth.getInterfaceModel().hardwareConnected())
                text += " Your MiniLab 3 needs no setup: CoolSynth handles it.";
            return text;
        }

        static juce::String instruction(cm::Place place)
        {
            using cm::Place;
            switch (place)
            {
                case Place::mainTurn:
                    return "The knob for browsing sounds and lists. Turn the knob you want a little right, then left, and let "
                           "go. No knob to spare? Press a button instead: it steps left, and the next step asks for a "
                           "button that steps right.";
                case Place::mainRight: return "The button for one step right.";
                case Place::mainPress: return "Press what you want for opening and loading: the browsing knob's own press, a button or a pad.";
                case Place::knob5:     return "The knob for turning pages. Turn it a little right, then left, and let go.";
                case Place::shift:     return "Press the button you want to hold as Shift: it makes the knobs move in small steps.";
                case Place::back:      return "Press the button you want for going back.";
                default:
                    break;
            }
            if (cm::isButtonPlace(place))
                return "Press the pad or button you want for it.";
            if (place >= Place::fader1 && place <= Place::fader4)
                return "Move the fader (or knob) you want for it up and down.";
            return "Turn the knob you want for it a little right, then left, and let go.";
        }

        void useProfile()
        {
            if (const auto* p = chosenProfile())
                cm::ControllerSetup::instance().setMap(p->map);
            repaint();
        }

        void beginSteps()
        {
            using cm::Place;
            steps = { Place::mainTurn, Place::mainPress, Place::knob5, Place::knob1, Place::knob2, Place::knob3, Place::knob4,
                      Place::knob6, Place::knob7, Place::knob8, Place::fader1, Place::fader2, Place::fader3, Place::fader4,
                      Place::pad1, Place::pad2, Place::pad3, Place::pad4, Place::pad5, Place::pad6, Place::pad7, Place::pad8,
                      Place::shift, Place::back };
            stepping = true;
            confirming = false;
            goToStep(0);
        }

        void endSteps()
        {
            listenNoMore();
            stepping = false;
            layOut();
        }

        void goToStep(int next)
        {
            if (next < 0)
                next = 0;
            if (next >= static_cast<int>(steps.size()))
            {
                endSteps();
                return;
            }
            step = next;
            heard = {};
            advanceAt = 0;
            layOut();
            listen();
        }

        void listen()
        {
            const auto place = steps[static_cast<std::size_t>(step)];
            auto& setup = cm::ControllerSetup::instance();
            juce::Component::SafePointer<ControllerCard> self(this);
            listening = true;
            waitingForOther = false;
            learnToken = setup.learn(&synth.getControllerInput(),
                        cm::isButtonPlace(place) ? cm::ControllerSetup::Expect::press : cm::ControllerSetup::Expect::turn,
                        [self, place](const cm::ControllerSetup::Heard& h)
                        {
                            if (self != nullptr)
                                self->heardControl(place, h);
                        },
                        [self](const juce::String& progress)
                        {
                            if (self != nullptr)
                            {
                                self->heard = progress;
                                self->repaint();
                            }
                        });
        }

        void listenNoMore()
        {
            if (listening)
                cm::ControllerSetup::instance().stopLearning(learnToken);
            listening = false;
            waitingForOther = false;
        }

        void heardControl(cm::Place place, const cm::ControllerSetup::Heard& h)
        {
            listening = false;
            auto& setup = cm::ControllerSetup::instance();
            auto map = setup.map();
            using cm::Place;
            if (h.button && ! cm::isButtonPlace(place))
            {
                if (place != Place::mainTurn)
                {
                    heard = "That was a button, but this needs a knob. Turn a knob, or press Skip.";
                    repaint();
                    listen();
                    return;
                }
                // No knob for browsing: two buttons, left and right.
                map.forget(Place::mainTurn);
                map.link(Place::mainLeft, h.control, cm::Encoding::absolute);
                if (step + 1 >= static_cast<int>(steps.size()) || steps[static_cast<std::size_t>(step + 1)] != Place::mainRight)
                    steps.insert(steps.begin() + step + 1, Place::mainRight);
                place = Place::mainLeft;
            }
            else
                map.link(place, h.control, h.encoding);
            if (map.name.isEmpty() || setup.origin() == cm::ControllerSetup::Origin::none)
                map.name = "Your controller";
            setup.setMap(std::move(map));
            heard = "Got it: " + h.control.describe() + (h.button ? juce::String() : ", " + cm::encodingName(h.encoding)) + ".";
            advanceAt = juce::Time::getMillisecondCounter() + 900; // a moment to read it, then the next step
            repaint();
        }

        void timerCallback() override
        {
            // Another CoolSynth window started learning meanwhile: this step waits until it is done, then listens again.
            auto& setup = cm::ControllerSetup::instance();
            if (listening && ! setup.learningWith(learnToken))
            {
                listening = false;
                waitingForOther = true;
                heard = "Another CoolSynth window is learning: this step waits for it.";
                repaint();
            }
            if (waitingForOther && stepping && ! setup.isLearning())
            {
                waitingForOther = false;
                heard = {};
                listen();
                repaint();
            }
            if (advanceAt != 0 && static_cast<juce::int32>(juce::Time::getMillisecondCounter() - advanceAt) >= 0)
            {
                advanceAt = 0;
                goToStep(step + 1);
            }
            if (! stepping)
                layOut(); // a controller plugged in or out, another program's save
        }

        void layOut()
        {
            cardArea = juce::Rectangle<int>(520, 570).withCentre(getLocalBounds().getCentre());
            auto r = cardArea.reduced(28, 22);
            auto head = r.removeFromTop(30);
            close.setBounds(head.removeFromRight(30));
            titleArea = head;
            r.removeFromTop(12);

            for (auto* c : std::initializer_list<juce::Component*> { &profiles, &use, &start, &forgetAll, &forgetYes, &forgetNo,
                                                                     &driverOn, &driverOff })
                c->setVisible(! stepping);
            const bool on = cm::ControllerSetup::instance().miniLabDriverOn();
            driverOn.setToggleState(on, juce::dontSendNotification);
            driverOff.setToggleState(! on, juce::dontSendNotification);
            for (auto* c : std::initializer_list<juce::Component*> { &previous, &skip, &done })
                c->setVisible(stepping);

            if (stepping)
            {
                stepLabel = r.removeFromTop(16);
                r.removeFromTop(6);
                placeArea = r.removeFromTop(34);
                r.removeFromTop(8);
                instructionArea = r.removeFromTop(76);
                r.removeFromTop(8);
                nowArea = r.removeFromTop(20);
                r.removeFromTop(10);
                heardArea = r.removeFromTop(44);
                auto buttons = r.removeFromBottom(30);
                previous.setBounds(buttons.removeFromLeft(90));
                buttons.removeFromLeft(8);
                skip.setBounds(buttons.removeFromLeft(90));
                done.setBounds(buttons.removeFromRight(90));
                previous.setEnabled(step > 0);
                repaint();
                return;
            }

            auto section = [&r](juce::Rectangle<int>& label, int height)
            {
                label = r.removeFromTop(16);
                auto row = r.removeFromTop(height);
                r.removeFromTop(12);
                return row;
            };
            statusText = section(statusLabel, 52);
            auto driverRow = section(driverLabel, 30);
            driverOn.setBounds(driverRow.removeFromLeft(70));
            driverOff.setBounds(driverRow.removeFromLeft(70));
            driverText = driverRow.withTrimmedLeft(12);
            auto ready = section(readyLabel, 70);
            auto row = ready.removeFromTop(30);
            profiles.setBounds(row.removeFromLeft(330));
            row.removeFromLeft(8);
            use.setBounds(row.removeFromLeft(80));
            readyText = ready.withTrimmedTop(6);
            auto stepsRow = section(stepsLabel, 70);
            start.setBounds(stepsRow.removeFromTop(30).withWidth(200));
            stepsText = stepsRow.withTrimmedTop(6);
            learnText = section(learnLabel, 36);
            auto forgetRow = section(forgetLabel, 30);
            forgetAll.setBounds(forgetRow.withWidth(140));
            forgetYes.setBounds(forgetRow.removeFromLeft(90));
            forgetRow.removeFromLeft(8);
            forgetNo.setBounds(forgetRow.removeFromLeft(90));
            forgetText = forgetRow.withTrimmedLeft(12);
            forgetAll.setVisible(! confirming);
            forgetYes.setVisible(confirming);
            forgetNo.setVisible(confirming);
            repaint();
        }
    };
}
// ---- The editor round the board (D375, WP04) ---------------------------------------------------------------

struct PanelEditor::Cards
{
    explicit Cards(SynthAudioProcessor& s) : prefs(s), controller(s) {}
    PrefsCard prefs;                 // over everything, hidden until Prefs is pressed (D197)
    ControllerCard controller;       // the controller setup, from Prefs or a right click (D211)
};

namespace
{
    const juce::String dotWord(juce::CharPointer_UTF8(" \xc2\xb7 "));

    /** What a name in the map is, for read_screen. */
    juce::String kindOf(juce::Component* c)
    {
        if (dynamic_cast<coolsynth::controls::Knob*>(c) != nullptr)
            return "knob";
        if (dynamic_cast<coolsynth::panel::Section*>(c) != nullptr)
            return "section";
        if (dynamic_cast<juce::TextEditor*>(c) != nullptr)
            return "text field";
        return {};
    }
}

PanelEditor::PanelEditor(SynthAudioProcessor& processor)
    : juce::AudioProcessorEditor(processor), synth(processor), model(processor.getInterfaceModel())
{
    coolsynth::panel::Board::Host host;
    host.showPrefs = [this] { showPreferences(); };
    host.learnMenu = [this](int knob, juce::Component& near) { showLearnMenu(knob, near); };
    host.learnSettingMenu = [this](const juce::String& id, const juce::String& label, juce::Component& near) { showLearnSettingMenu(id, label, near); };
    host.heightChanged = [this] { fitToDesign(); };
    host.onFrame = [this] { everyFrame(); };
    host.takeKeys = [this] { grabKeyboardFocus(); };
    panelBoard = std::make_unique<coolsynth::panel::Board>(synth, std::move(host));
    addAndMakeVisible(*panelBoard);
    cards = std::make_unique<Cards>(synth);
    panelBoard->addChildComponent(cards->prefs);        // last, so they lie over everything when shown (D197, D211)
    panelBoard->addChildComponent(cards->controller);
    cards->prefs.onReset = [this] { model.resetView(); panelBoard->catchUp(); };
    cards->prefs.onShown = [this](bool shown) { cards->prefs.nameIn(panelBoard->map(), shown); };
    cards->controller.onShown = [this](bool shown) { cards->controller.nameIn(panelBoard->map(), shown); };
    cards->prefs.onController = [this] { cards->controller.show(); placeCards(); };
    cards->prefs.onTheme = [this](int theme)
    {
        synth.choosePanelTheme(theme);
        panelBoard->setSkin(synth.panelTheme(), synth.panelValueMarks());
    };
    cards->prefs.onValueMarks = [this](bool on)
    {
        synth.choosePanelValueMarks(on);
        panelBoard->setSkin(synth.panelTheme(), synth.panelValueMarks());
    };
    // In a DAW, the CoolSynth whose window opened last drives the MiniLab (D211).
    synth.claimMiniLab();
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    shownHeight = designHeight();
    coolsynth::panel::trace("editor made, of processor " + juce::String::toHexString(reinterpret_cast<juce::pointer_sized_int>(&synth)) + ", the lid "
                            + (synth.getViewState().lidOpen ? "open" : "closed") + ", design height " + juce::String(shownHeight));
    setSize(designWidth, shownHeight);
    fitToDesign();
}

PanelEditor::~PanelEditor()
{
    coolsynth::panel::trace("editor gone, of processor " + juce::String::toHexString(reinterpret_cast<juce::pointer_sized_int>(&synth)));
    cancelLearning();
    if (cards != nullptr && panelBoard != nullptr)
    {
        cards->prefs.nameIn(panelBoard->map(), false);
        cards->controller.nameIn(panelBoard->map(), false);
        panelBoard->removeChildComponent(&cards->prefs);
        panelBoard->removeChildComponent(&cards->controller);
    }
}

int PanelEditor::designHeight() const { return panelBoard != nullptr ? panelBoard->designHeight() : 614; }

int PanelEditor::screenHeight() const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = isOnDesktop() || getPeer() != nullptr ? displays.getDisplayForRect(getScreenBounds()) : nullptr;
    if (display == nullptr)
        display = displays.getPrimaryDisplay();
    return display != nullptr ? juce::roundToInt(display->userBounds.getHeight()) : 100000;
}

void PanelEditor::fitToDesign()
{
    // The window keeps its scale and takes the board's new height; the resize corner keeps the new shape; and the
    // height asked for is never more than the screen has: then the scale is lowered first (Live and Cubase break when
    // a plugin grows past the screen).
    const int h = designHeight();
    const double scale = shownHeight > 0 && getHeight() > 0 ? static_cast<double>(getHeight()) / shownHeight : 1.0;
    shownHeight = h;
    const int maxHeight = screenHeight();
    if (auto* limits = getConstrainer())
    {
        limits->setFixedAspectRatio(static_cast<double>(designWidth) / h);
        limits->setSizeLimits(designWidth / 2, h / 2, juce::jmax(designWidth / 2, maxHeight * designWidth / h), juce::jmax(h / 2, maxHeight));
    }
    int height = juce::roundToInt(scale * h);
    if (height > maxHeight)
        height = maxHeight;
    const int width = juce::roundToInt(static_cast<double>(height) * designWidth / h);
    coolsynth::panel::trace("fit: design height " + juce::String(h) + ", scale " + juce::String(scale, 4) + ", the screen " + juce::String(maxHeight)
                            + ", the editor is " + juce::String(getWidth()) + " x " + juce::String(getHeight()) + ", asks " + juce::String(width)
                            + " x " + juce::String(height));
    if (width != getWidth() || height != getHeight())
        setSize(width, height);
    else
        resized();
    // The app's own window follows the editor's size a moment later: then it is moved up if it grew past the screen's
    // foot (seen in the app, WP05's check: the open lid ran under the taskbar). A host places its own window.
    if (juce::JUCEApplicationBase::isStandaloneApp())
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<PanelEditor>(this)]
        {
            if (safe != nullptr)
                safe->keepOnScreen();
        });
}

void PanelEditor::keepOnScreen()
{
    auto* window = getTopLevelComponent();
    if (window == nullptr || window == this || ! window->isOnDesktop())
        return;
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());
    if (display == nullptr)
        return;
    const auto area = display->userBounds.toNearestInt();
    const auto bounds = window->getBounds();
    if (bounds.getBottom() > area.getBottom())
        window->setTopLeftPosition(bounds.getX(), juce::jmax(area.getY(), area.getBottom() - bounds.getHeight()));
}

void PanelEditor::paint(juce::Graphics& g)
{
    // round the board when a host gives a size of another shape (the board is centred in it)
    g.fillAll(panelBoard->skin().colours.desk);
}

void PanelEditor::resized()
{
    coolsynth::panel::trace("resized: the editor is " + juce::String(getWidth()) + " x " + juce::String(getHeight()) + ", design height "
                            + juce::String(designHeight()) + (fitting ? ", fitting to the screen" : ""));
    if (! fitting && getHeight() > screenHeight())
    {
        // never taller than the screen: the scale is lowered to fit
        const juce::ScopedValueSetter<bool> guard(fitting, true);
        const int height = screenHeight();
        setSize(juce::roundToInt(static_cast<double>(height) * designWidth / designHeight()), height);
        return;
    }
    // A host may refuse or undo the size asked for: the board then scales to fit what it was given, centred
    const float w = static_cast<float>(designWidth), h = static_cast<float>(designHeight());
    const float scale = juce::jmin(static_cast<float>(getWidth()) / w, static_cast<float>(getHeight()) / h);
    // Centred on whole pixels: a window a pixel off the shape (the app's window at 175 % comes out 1281 wide, and JUCE's
    // standalone holder hands the editor that width with the height kept) leaves a pixel of edge, not a board half a
    // pixel over, whose kept images would all be resampled
    panelBoard->setTransform(juce::AffineTransform::scale(scale).translated(std::floor((static_cast<float>(getWidth()) - w * scale) * 0.5f),
                                                                             std::floor((static_cast<float>(getHeight()) - h * scale) * 0.5f)));
    panelBoard->scaleChanging();
    placeCards();
}

void PanelEditor::placeCards()
{
    // The cards cover the board; one taller than the board is drawn smaller to fit, its layout as it was.
    // GAP (WP04 question): Preferences with its two new rows is taller than the 614 of the board (546 with the keys
    // folded); here it is drawn smaller rather than laid out anew
    const auto area = panelBoard->getLocalBounds();
    const auto place = [&area](juce::Component& card, int natural)
    {
        const float scale = juce::jmin(1.0f, static_cast<float>(area.getHeight() - 20) / static_cast<float>(natural));
        card.setTransform(juce::AffineTransform::scale(scale));
        card.setBounds(0, 0, juce::roundToInt(static_cast<float>(area.getWidth()) / scale), juce::roundToInt(static_cast<float>(area.getHeight()) / scale));
    };
    place(cards->prefs, cards->prefs.naturalHeight() + 44);
    place(cards->controller, 570 + 20);
}

void PanelEditor::frameNow() { panelBoard->catchUp(); }

void PanelEditor::everyFrame()
{
    cards->prefs.refresh();
    // A Learn taken over by another CoolSynth window: this one's prompt goes.
    const auto& setup = coolsynth::midi::ControllerSetup::instance();
    if (learningHere && ! setup.learningWith(learnToken))
    {
        learningHere = false;
        panelBoard->setNotice({}, 1);
    }
    // The controller's word (D211): a ready setup found, said once in this program for a while; not while a Learn listens.
    if (setup.noticeSerial() != shownSetupNotice && ! learningHere)
    {
        shownSetupNotice = setup.noticeSerial();
        panelBoard->setNotice(setup.noticeText(), 9000);
    }
}

void PanelEditor::showControllerSetup(bool stepByStep)
{
    placeCards();
    cards->controller.show();
    if (stepByStep)
        cards->controller.startSteps();
}

void PanelEditor::showPreferences()
{
    placeCards();
    cards->prefs.show();
}

void PanelEditor::typeSearch(const juce::String& text) { panelBoard->typeSearch(text); }

bool PanelEditor::closeCards()
{
    // Escape stops a Learn and closes Prefs or the controller card first (D197, D211)
    if (cancelLearning())
        return true;
    if (cards->controller.isVisible())
    {
        cards->controller.hide();
        return true;
    }
    if (! cards->prefs.isVisible())
        return false;
    cards->prefs.hide();
    return true;
}

bool PanelEditor::keyPressed(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    if (key == juce::KeyPress::escapeKey && closeCards())
        return true;
    if (key == juce::KeyPress('f', juce::ModifierKeys::commandModifier, 0)) // Ctrl+F: the search field (D373)
    {
        panelBoard->focusSearch();
        return true;
    }
    if (key == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0))
    {
        synth.undo();
        panelBoard->catchUp();
        return true;
    }
    if (key == juce::KeyPress('y', juce::ModifierKeys::commandModifier, 0))
    {
        synth.redo();
        panelBoard->catchUp();
        return true;
    }
    // The sound list: up and down move through it, Page Up and Down five rows, Home and End to its ends, Enter loads
    // the row, Escape and Backspace go back one level (D181). The pad numbers are gone with the pads.
    if (code == juce::KeyPress::upKey) model.turnMain(-1);
    else if (code == juce::KeyPress::downKey) model.turnMain(1);
    else if (code == juce::KeyPress::pageUpKey) model.turnMain(-5);
    else if (code == juce::KeyPress::pageDownKey) model.turnMain(5);
    else if (code == juce::KeyPress::homeKey) model.turnMain(-10000);
    else if (code == juce::KeyPress::endKey) model.turnMain(10000);
    else if (code == juce::KeyPress::escapeKey || code == juce::KeyPress::backspaceKey) model.back();
    else if (code == juce::KeyPress::returnKey) model.pressMain();
    else
        return false;
    panelBoard->catchUp();
    return true;
}

// ---- The controller, one control at a time (D211) --------------------------------------------------------------

bool PanelEditor::cancelLearning()
{
    if (! learningHere)
        return false;
    learningHere = false;
    coolsynth::midi::ControllerSetup::instance().stopLearning(learnToken); // only this panel's own (review of D211)
    panelBoard->setNotice({}, 1);
    return true;
}

void PanelEditor::showLearnMenu(int knob, juce::Component& near)
{
    // A right click on a knob: learn a control for its place, or for the setting it shows. The new panel's knobs stand
    // where the old panel's were: the four macros knobs 1 to 4, Glide, Brightness and Space 6 to 8, Volume fader 4.
    namespace cm = coolsynth::midi;
    const auto place = knob == 9 ? cm::Place::fader4 : cm::knobPlace(knob);
    const auto& map = cm::ControllerSetup::instance().map();
    juce::PopupMenu menu;
    const auto* link = map.linkOf(place);
    menu.addSectionHeader(cm::placeName(place) + ": " + (link != nullptr ? link->control.describe() : juce::String("no control")));
    const bool followsPage = place >= cm::Place::knob1 && place <= cm::Place::knob4;
    // WP11's words: MIDI learn, Remove MIDI mapping, MIDI controller setup; a knob of 1 to 4 keeps which of its two each is
    menu.addItem(1, "MIDI learn" + juce::String(followsPage ? " (follows the page)" : ""));
    const auto knobLabel = near.getTitle(); // the panel knob's name ("Brightness"), for the learn's words
    juce::String parameterId, settingLabel;
    if (place >= cm::Place::knob1 && place <= cm::Place::knob8 && place != cm::Place::knob5)
        if (auto* p = model.knobParameter(cm::knobOf(place)))
        {
            parameterId = p->getParameterID();
            settingLabel = model.settingName(parameterId);
            const auto* setting = map.linkOf(parameterId);
            menu.addItem(2, "MIDI learn (on every page)" + (setting != nullptr ? ", now " + setting->control.describe() : juce::String()));
        }
    if (link != nullptr)
        menu.addItem(3, "Remove MIDI mapping" + juce::String(followsPage ? " (follows the page)" : ""));
    if (parameterId.isNotEmpty() && map.linkOf(parameterId) != nullptr)
        menu.addItem(4, "Remove MIDI mapping (on every page)");
    menu.addSeparator();
    menu.addItem(9, juce::String(juce::CharPointer_UTF8("MIDI controller setup\xe2\x80\xa6")));

    juce::Component::SafePointer<PanelEditor> self(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&near),
                       [self, place, parameterId, settingLabel, knobLabel](int chosen)
                       {
                           if (self == nullptr || chosen == 0)
                               return;
                           auto& setup = cm::ControllerSetup::instance();
                           auto changed = setup.map();
                           switch (chosen)
                           {
                               case 1: self->learn(static_cast<int>(place), {}, knobLabel); return;
                               case 2: self->learn(static_cast<int>(place), parameterId, settingLabel); return;
                               case 3: changed.forget(place); break;
                               case 4: changed.forget(parameterId); break;
                               case 9: self->showControllerSetup(false); return;
                               default: return;
                           }
                           setup.setMap(std::move(changed));
                           self->panelBoard->setNotice("MIDI mapping removed.", 2500);
                       });
}

void PanelEditor::showLearnSettingMenu(const juce::String& parameterId, const juce::String& settingLabel, juce::Component& near)
{
    // A right click on a knob that stands where no old panel's knob did (macros 5 to 8, D380): learn a control for its
    // setting, as the knobs 1 to 4 offer it beside their place, in WP11's words.
    namespace cm = coolsynth::midi;
    const auto& map = cm::ControllerSetup::instance().map();
    const auto* setting = map.linkOf(parameterId);
    juce::PopupMenu menu;
    menu.addSectionHeader(settingLabel + ": " + (setting != nullptr ? setting->control.describe() : juce::String("no control")));
    menu.addItem(2, "MIDI learn" + (setting != nullptr ? ", now " + setting->control.describe() : juce::String()));
    if (setting != nullptr)
        menu.addItem(4, "Remove MIDI mapping");
    menu.addSeparator();
    menu.addItem(9, juce::String(juce::CharPointer_UTF8("MIDI controller setup\xe2\x80\xa6")));

    juce::Component::SafePointer<PanelEditor> self(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&near),
                       [self, parameterId, settingLabel](int chosen)
                       {
                           if (self == nullptr || chosen == 0)
                               return;
                           auto& setup = cm::ControllerSetup::instance();
                           auto changed = setup.map();
                           switch (chosen)
                           {
                               case 2: self->learn(static_cast<int>(cm::Place::knob1), parameterId, settingLabel); return;
                               case 4: changed.forget(parameterId); break;
                               case 9: self->showControllerSetup(false); return;
                               default: return;
                           }
                           setup.setMap(std::move(changed));
                           self->panelBoard->setNotice("MIDI mapping removed.", 2500);
                       });
}

void PanelEditor::learn(int placeNumber, const juce::String& parameterId, const juce::String& settingLabel)
{
    // Listens for the next control moved, for a place or, with a parameter, for that setting.
    namespace cm = coolsynth::midi;
    const auto place = static_cast<cm::Place>(placeNumber);
    cancelLearning();
    const bool press = parameterId.isEmpty() && cm::isButtonPlace(place);
    // WP11: the knob's own name ("MIDI learn Brightness"), else the controller's place
    const auto what = settingLabel.isNotEmpty() ? settingLabel : cm::placeName(place);
    const auto escape = juce::String(juce::CharPointer_UTF8(" \xc2\xb7 Esc: cancel"));
    panelBoard->setNotice("MIDI learn " + what + ": " + (press ? "press a pad or button on your keyboard" : "turn a knob right, then left")
                              + escape, 0);
    learningHere = true;
    juce::Component::SafePointer<PanelEditor> self(this);
    learnToken = cm::ControllerSetup::instance().learn(
        &synth.getControllerInput(),
        press ? cm::ControllerSetup::Expect::press : cm::ControllerSetup::Expect::turn,
        [self, place, parameterId, what](const cm::ControllerSetup::Heard& h)
        {
            if (self == nullptr)
                return;
            self->learningHere = false;
            auto& setup = cm::ControllerSetup::instance();
            auto changed = setup.map();
            if (changed.name.isEmpty())
                changed.name = "Your controller";
            if (h.button && (parameterId.isNotEmpty() || ! cm::isButtonPlace(place)))
            {
                self->panelBoard->setNotice(what + " needs a knob, not a button. Right-click to retry.", 6000);
                return;
            }
            if (parameterId.isNotEmpty())
                changed.link(parameterId, h.control, h.encoding);
            else
                changed.link(place, h.control, h.encoding);
            setup.setMap(std::move(changed));
            // WP11: "Brightness: CC 74 ch 1 (knob)"
            const auto kind = cm::encodingName(h.encoding);
            self->panelBoard->setNotice(what + ": " + h.control.describe().replace(", channel ", " ch ")
                                            + (h.button ? juce::String() : " (" + (kind == "knob or fader" ? juce::String("knob") : kind) + ")"), 6000);
        },
        [self](const juce::String& progress)
        {
            if (self != nullptr)
                self->panelBoard->setNotice(progress + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 Esc: cancel")), 0);
        });
}

// ---- For the MCP server (D227): the panel as text, a click by name, a picture of one part -------------------------

juce::String PanelEditor::describeForMcp(bool withNames)
{
    panelBoard->catchUp();
    auto& board = *panelBoard;
    juce::StringArray out;
    const auto& view = synth.getViewState();
    static const char* const tabWords[] { "Layer A", "Layer B", "the Matrix" };
    const auto lid = view.lidOpen ? "the lid open on " + juce::String(tabWords[juce::jlimit(0, 2, view.tab)])
                                        + (view.tab == 2 ? (view.matrixAsGrid ? " as a grid" : " as a list") : juce::String())
                                  : juce::String("the lid closed");
    out.add("CoolSynth's panel: " + juce::String(designWidth) + " x " + juce::String(designHeight()) + " design pixels, " + lid
            + (view.keysFolded ? ", the keys folded" : "") + ", " + (synth.panelTheme() == 1 ? "silver" : "graphite")
            + (synth.panelValueMarks() ? "" : ", no value marks on knobs") + ".");
    if (cards->prefs.isVisible() || cards->controller.isVisible())
        out.add("A card covers the panel: " + juce::String(cards->prefs.isVisible() ? "Preferences" : "the controller setup")
                + " (its names are prefs.* or controller.close below; click 'escape' closes it; the panel below is as follows).");
    if (cards->prefs.isVisible())
        out.add("  Not clicked through here: Save sound, Audio and MIDI settings, Reset the sound, Claude (MCP) On and Off "
                "(they open windows or cut this connection).");
    out.add("PLAY STRIP: " + board.playStrip().says());
    out.add("  the live picture: " + board.playStrip().pictureSays());
    if (! view.lidOpen)
        out.add("SOUND LIST: " + board.soundList().says().trimStart());
    else
    {
        out.add("EDITOR (the lid open): the tab " + board.editor().says());
        if (view.tab == 2)
            out.add("MATRIX: " + board.matrix().says().trimStart());
        else
            out.add("RACK: " + board.rack().says()); // WP06: each card with its type and its four values
    }
    out.add("HINT LINE: " + board.hintLine().says());
    if (! view.keysFolded)
        out.add("KEYS: " + board.keysRow().says());
    if (! withNames)
    {
        // after a click: what the panel says, without the list of every name (some 4000 tokens with the Matrix open)
        out.add("(read_screen lists every name)");
        return out.joinIntoString("\n");
    }
    out.add("NAMES (for click; screenshot takes them too, and 'x,y,w,h' in the design's pixels):");
    const auto shownNow = [&board](const juce::Component* c)
    {
        for (auto* at = c; at != nullptr && at != &board; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return true;
    };
    for (const auto& e : board.map().all())
    {
        const auto kind = kindOf(e.component);
        const auto value = e.valueText ? e.valueText() : juce::String();
        // a name whose part is not on the panel now (the sound list under an open lid, the Matrix on a layer's tab)
        const bool away = ! shownNow(e.component) && ! value.contains("not in view") && ! value.contains("scrolled out of view");
        out.add("  " + e.name + ": " + (kind.isNotEmpty() && ! value.startsWith(kind) ? kind + (value.isNotEmpty() ? ", " : "") : juce::String()) + value
                + (away ? " (not shown now)" : ""));
    }
    out.add("  (a knob takes a value from 0 to 1 with click, set as one drag; so does a routing's matrix.row.N.amount, 0.5 its "
            "middle, none, and a lens's matrix.cell.* name; matrix.row.N.source, .via and .curve take a choice by its name; a row, a lens, a "
            "tab, a fold (matrix.fixed.A), a button or keys.fold is clicked; on a layer's tab a card's .knob.N and .bar.N and the box's "
            "box.row.N.amount take a value, a card's .type a type by name, and a card, its .compact, .more, .knob.N.name, a row's "
            "rack.A.sources, .filters, .effects and box.close, box.matrix, box.reset are clicked)");
    out.add("SECOND NAMES: layer.A, layer.B: Home on that layer, its rooms and sounds in the sound list; chain.A.<code>, "
            "chain.B.<code> (G1, P2, E1, L1, I3, F2): that slot of the sound for the MiniLab's knobs and the panel tool "
            "(nothing on this panel shows it yet)");
    const auto device = model.deviceScreen();
    out.add("MINILAB DISPLAY: \"" + device.line1 + "\" / \"" + device.line2 + "\"");
    return out.joinIntoString("\n");
}

juce::String PanelEditor::clickForMcp(const juce::String& name, std::optional<double> value, const juce::String& choice)
{
    panelBoard->catchUp();
    const auto clicked = [&](const juce::String& extra = {})
    {
        panelBoard->catchUp();
        return "Clicked " + name + extra + ".";
    };
    // A routing's parts (WP05, D378): its row comes into view first; its amount takes a value, its source, "scaled by"
    // and its curve a choice by name. A lens of the grid takes a value as its row's amount does.
    if (name.startsWith("matrix.row.") || (name.startsWith("matrix.cell.") && value.has_value()))
    {
        using Matrix = coolsynth::panel::Matrix;
        auto& matrix = panelBoard->matrix();
        const bool cell = name.startsWith("matrix.cell.");
        const auto rest = name.fromFirstOccurrenceOf("matrix.row.", false, false);
        const auto part = cell ? juce::String("amount") : rest.fromFirstOccurrenceOf(".", false, false);
        const int line = cell ? matrix.lineOfCell(panelBoard->map().find(name)) : matrix.lineAt(rest.upToFirstOccurrenceOf(".", false, false).getIntValue() - 1);
        if (panelBoard->map().find(name) == nullptr || line < 0)
            return "Nothing called '" + name + "' to click; read_screen lists the names.";
        matrix.bringIntoView(line);
        juce::String error;
        if (part == "amount")
        {
            if (! value.has_value())
                return "Not set: " + name + " is an amount; give it a value from 0 to 1 of its bar (0.5 is none).";
            if (! matrix.setAmountFromOutside(line, static_cast<float>(*value), error))
                return "Not set: " + name + ": " + error + ".";
            return clicked(" to " + juce::String(*value, 3) + " (" + matrix.amountText(line) + ")");
        }
        if (part == "source" || part == "via" || part == "curve")
        {
            const auto menu = part == "source" ? Matrix::Menu::source : part == "via" ? Matrix::Menu::via : Matrix::Menu::curve;
            if (choice.isEmpty())
                return "Not set: " + name + " takes a choice by name, one of: " + matrix.choicesFor(line, menu).joinIntoString(", ") + ".";
            if (! matrix.choose(line, menu, choice, error))
                return "Not set: " + name + ": " + error + ".";
            return clicked(" to " + choice.trim());
        }
    }
    // The second names the listening pass uses (D227): what they meant, as far as it is there in this package
    if (name == "layer.A" || name == "layer.B")
    {
        model.openHomeFor(name.endsWith("A") ? 0 : 1);
        return clicked();
    }
    if (name.startsWith("chain."))
    {
        const auto rest = name.fromFirstOccurrenceOf(".", false, false);
        const int layer = rest.startsWith("B") ? 1 : 0;
        const auto code = rest.fromFirstOccurrenceOf(".", false, false);
        for (int section = 0; section < InterfaceModel::sectionCount; ++section)
        {
            const auto slots = model.slotsOf(section, layer);
            for (int i = 0; i < static_cast<int>(slots.size()); ++i)
                if (slots[static_cast<std::size_t>(i)].code == code)
                {
                    model.openSlot(layer, section, i);
                    return clicked();
                }
        }
        return "Nothing called '" + name + "' to click; read_screen lists the names.";
    }
    if (name == "escape") // the Escape key: closes a card, stops a learn, or goes back one level in the list
    {
        const bool card = cards->prefs.isVisible() || cards->controller.isVisible();
        keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
        return clicked(card ? " (the card closed)" : " (back one level)");
    }
    auto* c = panelBoard->map().find(name);
    if (c == nullptr)
        return "Nothing called '" + name + "' to click; read_screen lists the names.";
    if (auto* button = dynamic_cast<juce::Button*>(c)) // a card's button, as its click does
    {
        if (button->onClick)
            button->onClick();
        return clicked();
    }
    // WP06: a card's type, and a file a slot reads in, take a choice by its name; with none, the choices are listed
    if (auto* choosable = dynamic_cast<coolsynth::panel::Choosable*>(c);
        choosable != nullptr && (choice.isNotEmpty() || name.endsWith(".type") || dynamic_cast<coolsynth::panel::Clickable*>(c) == nullptr))
    {
        if (choice.isEmpty())
            return "Not set: " + name + " takes a choice by name, one of: " + choosable->choices().joinIntoString(", ") + ".";
        juce::String said;
        if (! choosable->choose(choice, said))
            return "Not set: " + name + ": " + said + ".";
        return clicked(" to " + said);
    }
    // WP06: a compact card's bar and an amount in the knob's box take a value from 0 to 1, as a knob
    if (auto* settable = dynamic_cast<coolsynth::panel::Settable*>(c))
    {
        if (! value.has_value())
            return "Not set: " + name + " takes a value from 0 to 1" + (name.startsWith("box.") ? " of its bar (0.5 is none)." : ".");
        juce::String said;
        if (! settable->setFromOutside(static_cast<float>(juce::jlimit(0.0, 1.0, *value)), said))
            return "Not set: " + name + ": " + said + ".";
        return clicked(" to " + juce::String(*value, 3) + " (" + said + ")");
    }
    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(c))
    {
        if (! knob->hasSetting())
            return "Not set: " + name + " has no setting.";
        if (! value.has_value())
            return "Not set: " + name + " is a knob; give it a value from 0 to 1.";
        knob->setFromOutside(static_cast<float>(juce::jlimit(0.0, 1.0, *value)));
        return clicked(" to " + juce::String(*value, 3) + " (" + knob->valueText() + ")");
    }
    if (auto* field = dynamic_cast<juce::TextEditor*>(c))
    {
        field->grabKeyboardFocus();
        return clicked(" (it has the keys now)");
    }
    if (auto* readout = dynamic_cast<coolsynth::panel::Readout*>(c); readout != nullptr && ! readout->clickable())
        return "Not clicked: " + name + " can only be read.";
    if (auto* target = dynamic_cast<coolsynth::panel::Clickable*>(c))
    {
        target->click();
        return clicked();
    }
    return "Not clicked: " + name + " can only be read.";
}

juce::Image PanelEditor::pictureForMcp(const juce::String& name, float zoom, juce::String& error)
{
    panelBoard->catchUp();
    auto& board = *panelBoard;
    juce::Rectangle<int> area;
    const auto key = name.trim();
    const auto inView = [&board](juce::Component* c)
    {
        for (auto* at = c; at != nullptr && at != &board; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    };
    if (auto* c = board.map().find(key); inView(c))
        area = board.getLocalArea(c, c->getLocalBounds());
    else
    {
        juce::StringArray parts;
        parts.addTokens(key, ",", {});
        if (parts.size() == 4)
            area = { parts[0].trim().getIntValue(), parts[1].trim().getIntValue(), parts[2].trim().getIntValue(), parts[3].trim().getIntValue() };
    }
    area = area.getIntersection(board.getLocalBounds());
    if (area.isEmpty())
    {
        error = "No part called '" + name + "' in view: a section (playStrip, soundList with the lid closed, editor and matrix with it open, "
                "hintLine, keysRow), any name read_screen lists, "
                "or x,y,w,h in the " + juce::String(designWidth) + " x " + juce::String(designHeight()) + " panel.";
        return {};
    }
    return board.createComponentSnapshot(area, true, juce::jlimit(1.0f, 3.0f, zoom));
}

// ---- Options (D174) ------------------------------------------------------------------------------------

juce::String PanelEditor::cpuSummary(const SynthAudioProcessor& synth)
{
    const auto load = synth.cpuLoad();
    juce::String text = "CPU " + juce::String(juce::roundToInt(load.percent[0])) + "%, slowest block "
                        + juce::String(juce::roundToInt(100.0f * load.worstBlock)) + "%";
    if (load.threads > 1)
    {
        text << ", helpers";
        for (int t = 1; t < load.threads; ++t)
            text << " " << juce::roundToInt(load.percent[static_cast<std::size_t>(t)]);
        text << "%";
    }
    return text;
}

void PanelEditor::showOptions(SynthAudioProcessor& synth, juce::Component& target)
{
    const bool multiCore = synth.multiCore();
    const auto& workers = coolsynth::synth::v3::AudioWorkers::instance();
    juce::PopupMenu menu;
    menu.addItem(9, "Save sound...");
    menu.addSeparator();
    if (synth.showAudioSettings)
    {
        menu.addItem(1, "Audio and MIDI settings...");
        menu.addSeparator();
    }
    menu.addSectionHeader("Multi-core");
    menu.addItem(2, "Auto: sounds that overlap play on several cores", true, multiCore);
    menu.addItem(3, "Off: everything on the audio thread", true, ! multiCore);
    menu.addSeparator();
    menu.addSectionHeader("Velocity curve");
    const int curve = synth.velocityCurve();
    menu.addItem(6, "Soft: a light touch plays loud", true, curve == SynthAudioProcessor::softCurve);
    menu.addItem(7, "Normal: as played", true, curve == SynthAudioProcessor::normalCurve);
    menu.addItem(8, "Hard: loud takes a firm touch", true, curve == SynthAudioProcessor::hardCurve);
    menu.addSeparator();
    menu.addSectionHeader("The last second");
    menu.addItem(4, cpuSummary(synth) + " of the time", false, false);
    menu.addItem(5, "This computer: " + workers.cpu().describe() + "; " + juce::String(workers.workerCount())
                        + (workers.workerCount() == 1 ? " helper" : " helpers"), false, false);
    juce::Component::SafePointer<juce::Component> safeTarget(&target);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target),
                       [&synth, safeTarget](int chosen)
                       {
                           if (safeTarget == nullptr)
                               return; // the window closed meanwhile
                           if (chosen == 1 && synth.showAudioSettings)
                               synth.showAudioSettings();
                           else if (chosen == 2 || chosen == 3)
                               synth.chooseMultiCore(chosen == 2);
                           else if (chosen >= 6 && chosen <= 8)
                               synth.chooseVelocityCurve(chosen - 6);
                           else if (chosen == 9)
                               askToSaveSound(synth, *safeTarget);
                       });
}

void PanelEditor::askToSaveSound(SynthAudioProcessor& synth, juce::Component& near)
{
    // A name for the sound as it is now (D180); the name it has is offered. Async: nothing waits on the window.
    auto* window = new juce::AlertWindow("Save sound", "Sound name:", juce::MessageBoxIconType::NoIcon, &near);
    window->addTextEditor("name", synth.getPatchName());
    window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::Component> safeNear(&near);
    window->enterModalState(true, juce::ModalCallbackFunction::create([&synth, window, safeNear](int result)
    {
        if (result != 1 || safeNear == nullptr)
            return;
        const auto name = window->getTextEditorContents("name");
        const auto saved = [&synth, safeNear](SynthAudioProcessor::SaveResult r, const juce::String& what)
        {
            if (r == SynthAudioProcessor::SaveResult::failed && safeNear != nullptr)
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save sound",
                                                       "Could not save \"" + what + "\" to " + coolsynth::presets::MySounds::folder().getFullPathName() + ".");
            else if (r == SynthAudioProcessor::SaveResult::saved)
                synth.getInterfaceModel().refreshMySounds();
        };
        const auto result1 = synth.saveMySound(name, false);
        if (result1 != SynthAudioProcessor::SaveResult::exists)
        {
            saved(result1, name);
            return;
        }
        // That name is taken: replace it, or not. Each button's result code is explicit (JUCE 9 deprecates the
        // OK/Cancel shortcut that numbered them by position).
        juce::AlertWindow::showAsync(juce::MessageBoxOptions {}
                                         .withIconType(juce::MessageBoxIconType::QuestionIcon)
                                         .withTitle("Save sound")
                                         .withMessage("\"" + coolsynth::presets::MySounds::cleanName(name) + "\" already exists. Replace?")
                                         .withButton(juce::MessageBoxButtonOptions("Replace", 1).withRole(juce::MessageBoxButtonRole::destroy))
                                         .withButton(juce::MessageBoxButtonOptions("Cancel", 0).withRole(juce::MessageBoxButtonRole::cancel))
                                         .withAssociatedComponent(safeNear.getComponent()),
                                     [&synth, name, saved](int replace)
                                     {
                                         if (replace == 1)
                                             saved(synth.saveMySound(name, true), name);
                                     });
    }), true);
}

