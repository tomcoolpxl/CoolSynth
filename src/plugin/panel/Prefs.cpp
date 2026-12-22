#include "plugin/panel/Prefs.h"
#include "plugin/panel/FloatShadow.h"

#include <map>

#include "interface/InterfaceModel.h"
#include "plugin/panel/AboutBox.h"
#include "midi/ControllerSetup.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/KeysRow.h"
#include "synth/v3/AudioWorkers.h"
#include "ui/controls/Knob.h"

/*
    Layout: coolsynth-etched-prefs.html, measured at one CSS pixel on one device pixel (build/wp11-prefs-measure/):
    the plate (.prefs) 760 wide, its 1 px edge, 16 above and 20 at the sides inside it, 14 under the foot; the head 26
    high, 16 above the columns; two columns 345 and 346 wide, 28 apart with a 1 px line at the right one's left edge;
    a row's name (.silk, in the lettering's colour), 15.5 under its top its caps (26 high, 6 apart), 47.5 under its top
    the line of words (11.5 px, 14.95 a line); rows 16 apart; the foot 16 under the columns, a 1 px line, "CPU" 11 under
    it and the two lines of numbers at 25.5 and 42. Centred in the board.
*/
namespace coolsynth::panel
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));

        // 0.17.0 (WP41): the designer's measures; the plate 10 round, 20 at the sides, 16 above and under, the head and the
        // buttons 28 high (his control), the title Inter 12 SemiBold, the lines Inter 11 Regular
        constexpr float edge = 1.0f, padTop = 16.0f, padSide = 20.0f, padBottom = 16.0f;
        constexpr float headHeight = screen::control, headGap = 16.0f;
        constexpr float columnWidth[2] { 345.0f, 346.0f }, columnGap = 28.0f;
        // every row on whole pixels (D406): the name, 16 under its top the buttons (28 high, 6 apart), 6 under them the line
        constexpr float capsDown = 16.0f, capHeight = screen::control, capGap = 6.0f, saysDown = capsDown + capHeight + 6.0f, saysHeight = 14.95f;
        constexpr float rowWithoutSays = capsDown + capHeight, rowWithSays = saysDown + 15.0f, rowGap = 16.0f;
        constexpr float moreDown = 16.0f; // a row's second line of words (WP30 prefs-size)
        constexpr float footGap = 16.0f, footLabelDown = 11.0f, footLine1 = 26.0f, footLine2 = 42.0f, footHeight = 54.0f, lineHeight = 11.5f;
        constexpr float versionGap = 12.0f, versionLineWidth = 200.0f, versionLineHeight = 14.0f;
        constexpr float contentX = edge + padSide, contentTop = edge + padTop;

        juce::Font titleFont() { return screen::title(); }

        /** A button's width from Inter (WP41): the words and 12 each side; a switch's the words and 34; the × 28 square. */
        float capWidth(const CapButton& b)
        {
            if (b.square)
                return screen::control;
            return b.switchDot ? screen::switchWidth(b.text()) : screen::buttonWidth(b.text());
        }

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }
    }

    // ---- The plate ---------------------------------------------------------------------------------------------------

    class Prefs::Plate final : public Section
    {
    public:
        Plate(Context c, Prefs& o) : Section(std::move(c)), owner(o), synth(o.synth),
              close(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xc3\x97")), false),
              save(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Save sound\xe2\x80\xa6")), false),
              audio(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Audio and MIDI settings\xe2\x80\xa6")), false),
              controller(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Set up\xe2\x80\xa6")), false),
              reset(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Reset sound\xe2\x80\xa6")), false),
              resetYes(skin(), repaints(), "Reset", false),
              resetNo(skin(), repaints(), "Cancel", false),
              cpuLoad(repaints(), [this] { return owner.words.cpuLoad ? owner.words.cpuLoad() : juce::String(); },
                      [this](juce::Graphics& g, const juce::String& t) { letter(g, controls::Knob::numberFont(), skin().colours.number, t, 0.0f, lineHeight * 0.5f, 2000.0f); }),
              cpuCores(repaints(), [this] { return owner.words.cpuCores ? owner.words.cpuCores() : juce::String(); },
                       [this](juce::Graphics& g, const juce::String& t) { letter(g, controls::Knob::numberFont(), skin().colours.number, t, 0.0f, lineHeight * 0.5f, 2000.0f); }),
              // 0.34.0 (D662): the About box's version line, at the foot's right on "CPU"'s line (in three columns, with no
              // foot, in the head before the x as before)
              versionLine(repaints(), [] { return AboutBox::versionWords(); },
                          [this](juce::Graphics& g, const juce::String& t)
                          {
                              letter(g, type::silk(), skin().colours.dim, t, 0.0f, versionLineHeight * 0.5f, static_cast<float>(versionLine.getWidth()),
                                     juce::Justification::centredRight);
                          })
        {
            makeSeeThrough();
            close.square = true;
            close.centred = true;
            close.onClick = [this] { owner.hide(); };
            save.onClick = [this]
            {
                owner.hide();
                if (owner.actions.saveSound)
                    owner.actions.saveSound();
            };
            // the settings open in a window of their own; Preferences stays open behind them (D199)
            audio.onClick = [this] { if (synth.showAudioSettings) synth.showAudioSettings(); };
            controller.onClick = [this]
            {
                owner.hide();
                if (owner.actions.controllerSetup)
                    owner.actions.controllerSetup();
            };
            // Reset asks first, in the card (D199)
            reset.onClick = [this] { confirm(true); };
            resetNo.onClick = [this] { confirm(false); };
            resetYes.onClick = [this]
            {
                confirm(false);
                synth.resetSound();
                if (owner.actions.resetDone)
                    owner.actions.resetDone();
                owner.hide();
            };
            const auto& sizes = coolsynth::midi::ControllerSetup::keyboardSizes;
            for (std::size_t i = 0; i < sizes.size(); ++i)
            {
                const int size = sizes[i];
                auto b = std::make_unique<CapButton>(skin(), repaints(), size == 0 ? juce::String("Off") : juce::String(size), false);
                b->switchDot = true; // WP41: the designer's switch, the chosen one on
                b->lit = [size] { return coolsynth::midi::ControllerSetup::instance().keyboardKeys() == size; };
                b->onClick = [size] { coolsynth::midi::ControllerSetup::instance().setKeyboardKeys(size); };
                b->kind = CapButton::Kind::radio; // WP12: a choice of its row (its group), checked while chosen
                keySize.push_back(std::move(b));
            }
            const auto choices = [this](std::vector<std::unique_ptr<CapButton>>& set, std::initializer_list<const char*> names,
                                        std::function<bool(int)> lit, std::function<void(int)> pick)
            {
                int i = 0;
                for (const auto* n : names)
                {
                    auto b = std::make_unique<CapButton>(skin(), repaints(), n, false);
                    b->switchDot = true; // WP41: the designer's switch, the chosen one on
                    b->lit = [lit, i] { return lit(i); };
                    b->onClick = [pick, i] { pick(i); };
                    b->kind = CapButton::Kind::radio; // WP12: a choice of its row, checked while chosen
                    set.push_back(std::move(b));
                    ++i;
                }
            };
            // WINDOW SIZE (0.10.1, WP22 pick 1 A): numbers without "%", as KEYBOARD SIZE's; the size in use lit, none for a
            // size dragged with the corner
            for (const int percent : Prefs::windowSizes)
            {
                auto b = std::make_unique<CapButton>(skin(), repaints(), juce::String(percent), false);
                b->switchDot = true; // WP41: the designer's switch, the chosen one on
                b->lit = [this, percent] { return std::abs(synth.keptEditorScale() * 100.0 - percent) < 0.5; };
                b->onClick = [this, percent] { if (owner.actions.windowSize) owner.actions.windowSize(percent); };
                b->kind = CapButton::Kind::radio;
                size.push_back(std::move(b));
            }
            choices(multi, { "Auto", "Off" }, [this](int i) { return synth.multiCore() == (i == 0); }, [this](int i) { synth.chooseMultiCore(i == 0); });
            // 0.27.0: Quality, the computer's, as Multicore
            choices(quality, { "Standard", "High" }, [this](int i) { return synth.highQuality() == (i == 1); }, [this](int i) { synth.chooseHighQuality(i == 1); });
            choices(curve, { "Soft", "Normal", "Hard" }, [this](int i) { return synth.velocityCurve() == i; }, [this](int i) { synth.chooseVelocityCurve(i); });
            // the looks, Ice first (0.11.0: Ice is the default); the saved numbers stay 0 Fresh, 1 Ice
            choices(theme, { "Ice", "Fresh" }, [this](int i) { return synth.panelTheme() == 1 - i; },
                    [this](int i) { if (owner.actions.theme) owner.actions.theme(1 - i); });
            choices(arcs, { "On", "Off" }, [this](int i) { return synth.panelValueMarks() == (i == 0); },
                    [this](int i) { if (owner.actions.valueArcs) owner.actions.valueArcs(i == 0); });
            choices(mcp, { "Off", "On" }, [this](int i) { return (synth.mcpServerOn && synth.mcpServerOn()) == (i == 1); },
                    [this](int i) { if (synth.chooseMcpServer) synth.chooseMcpServer(i == 1); });
            // 0.23.0: MIDI clock in (TODO 25, D235), the app's: Off, Tempo (Auto), Tempo with Start and Stop
            choices(clock, { "Off", "Tempo", "Tempo + Start/Stop" }, [this](int i) { return synth.midiClockIn() == i; },
                    [this](int i) { synth.chooseMidiClockIn(i); });

            // the lines of words under a row (.says)
            // a line too long for its column ends in "…" (none does at the longest words measured)
            const auto says = [this](int column, std::function<juce::String()> read)
            {
                return std::make_unique<Readout>(repaints(), std::move(read), [this, column](juce::Graphics& g, const juce::String& t)
                {
                    const auto font = saysFont();
                    letter(g, font, skin().colours.dim, HintLine::fitted(t, font, contentWidthOf(column)), 0.0f, saysHeight * 0.5f, 2000.0f);
                });
            };
            // U2: "48.0 kHz · 128 samples · Windows Audio · Speakers", or why nothing plays
            audioSays = says(0, [this] { return synth.soundOutputWords ? synth.soundOutputWords() : juce::String(); });
            controllerSays = says(0, [this] { return owner.words.controller ? owner.words.controller() : juce::String(); });
            keysSays = says(0, [this]
            {
                return synth.getInterfaceModel().hardwareConnected() ? juce::String("MiniLab 3 detected: 25 keys.")
                                                                     : juce::String("Marks your keyboard's range on the on-screen keys.");
            });
            resetSays = says(0, [] { return juce::String("Loads the default sound and clears layer B. Continue?"); });
            multiSays = says(1, [this] { return synth.multiCore() ? juce::String("Auto: voices run on several CPU cores.") : juce::String("Off: everything on the audio thread."); });
            qualitySays = says(1, [this] { return synth.highQuality() ? juce::String("High: cleaner highs, about twice the CPU.") : juce::String("Standard: the usual sound and CPU."); });
            curveSays = says(1, [this]
            {
                const int c = synth.velocityCurve();
                return c == SynthAudioProcessor::softCurve ? juce::String("Full volume with light playing.")
                     : c == SynthAudioProcessor::hardCurve ? juce::String("Needs harder playing for full volume.") : juce::String("Linear.");
            });
            mcpSays = says(1, [this] { return owner.words.mcp ? owner.words.mcp() : juce::String(); });
            sizeSays = says(1, [] { return juce::String("In per cent. New windows open at it."); });
            sizeMore = says(1, [this] { return owner.words.windowSize ? owner.words.windowSize() : juce::String(); });
            // in the column it sits in: the left one in two columns, the middle one in three (both 345 or wider)
            clockSays = says(1, [this]
            {
                if (const double bpm = synth.followedClockTempo(); bpm > 0.0)
                    return "Following a MIDI clock: " + juce::String(bpm, 1) + " BPM.";
                const int mode = synth.midiClockIn();
                return mode == SynthAudioProcessor::clockOff ? juce::String("Off: the app's own tempo.")
                     : mode == SynthAudioProcessor::clockTempo ? juce::String("Follows a clock's tempo; keeps it when the clock stops.")
                                                               : juce::String("Follows a clock's tempo, Start and Stop.");
            });

            for (auto* b : allCaps())
            {
                b->small = true; // 0.13.2: on the box, the designer's small button
                addChildComponent(*b);
            }
            for (auto* r : allSays())
                addChildComponent(*r);
            addAndMakeVisible(cpuLoad);
            addAndMakeVisible(cpuCores);
            addAndMakeVisible(versionLine);
            versionLine.refresh();
        }

        std::vector<CapButton*> allCaps()
        {
            std::vector<CapButton*> all { &close, &save, &audio, &controller, &reset, &resetYes, &resetNo };
            for (auto* set : { &keySize, &multi, &quality, &curve, &theme, &arcs, &size, &mcp, &clock })
                for (auto& b : *set)
                    all.push_back(b.get());
            return all;
        }

        std::vector<Readout*> allSays()
        {
            return { audioSays.get(), controllerSays.get(), keysSays.get(), resetSays.get(), multiSays.get(), qualitySays.get(), curveSays.get(), mcpSays.get(),
                     sizeSays.get(), sizeMore.get(), clockSays.get() };
        }

        /** A row: its name, its caps, its line of words (or none), its column; a second line 16 under the first (WINDOW
            SIZE's, WP30's prefs-size). */
        struct Item
        {
            juce::String label;
            std::vector<CapButton*> caps;
            Readout* says = nullptr;
            int column = 0;
            float top = 0.0f;
            Readout* more = nullptr;
        };

        /** The rows as they show now: the app's two, Reset asking or not. */
        std::vector<Item> items()
        {
            std::vector<Item> all;
            const auto caps = [](std::vector<std::unique_ptr<CapButton>>& set)
            {
                std::vector<CapButton*> out;
                for (auto& b : set)
                    out.push_back(b.get());
                return out;
            };
            // two columns: the app's and the sound's rows left, the panel's right; three: Reset to Velocity curve in the
            // middle one, Theme on in the right one
            const bool three = columns == 3;
            all.push_back({ "Sound", { &save }, nullptr, 0 });
            if (withAudio)
                all.push_back({ "Audio and MIDI", { &audio }, audioSays.get(), 0 }); // the device playing, or why none (U2)
            all.push_back({ "MIDI controller", { &controller }, controllerSays.get(), 0 });
            all.push_back({ "Keyboard size", caps(keySize), keysSays.get(), 0 });
            // 0.23.0: the app's MIDI clock in, under Keyboard size in two columns; in three under Velocity curve, where the
            // middle column has the room (it then ends as high as the left one)
            if (withClock && ! three)
                all.push_back({ "MIDI clock in", caps(clock), clockSays.get(), 0 });
            if (confirming)
                all.push_back({ "Reset", { &resetYes, &resetNo }, resetSays.get(), three ? 1 : 0 });
            else
                all.push_back({ "Reset", { &reset }, nullptr, three ? 1 : 0 });
            all.push_back({ "Multicore", caps(multi), multiSays.get(), 1 });
            // 0.27.0: in two columns under Reset, the left one (a sixth row on the right is too tall for a host's 587); in
            // three after Multicore
            all.push_back({ "Quality", caps(quality), qualitySays.get(), three ? 1 : 0 });
            all.push_back({ "Velocity curve", caps(curve), curveSays.get(), 1 });
            if (withClock && three)
                all.push_back({ "MIDI clock in", caps(clock), clockSays.get(), 1 });
            all.push_back({ "Theme", caps(theme), nullptr, three ? 2 : 1 });
            all.push_back({ "Knob value arcs", caps(arcs), nullptr, three ? 2 : 1 });
            all.push_back({ "Window size", caps(size), sizeSays.get(), three ? 2 : 1, 0.0f, sizeMore.get() });
            if (withMcp)
                all.push_back({ "MCP server", caps(mcp), mcpSays.get(), three ? 2 : 1 });
            return all;
        }

        /** A column's left edge: a further one 1 back over the gap, where its 1 px line is (.col2 + .col2: margin -1); a
            third (0.10.1, a board too low for two) as wide as the second, after it. */
        [[nodiscard]] static float columnX(int c)
        {
            return c == 0 ? contentX : contentX + columnWidth[0] + columnGap - 1.0f + static_cast<float>(c - 1) * columnWidth[1];
        }
        /** Its content: a further one's after its line and 28 (padding-left). */
        [[nodiscard]] static float contentXOf(int c) { return c == 0 ? contentX : columnX(c) + 1.0f + columnGap; }
        [[nodiscard]] static float contentWidthOf(int c) { return c == 0 ? columnWidth[0] : columnWidth[1] - columnGap - 1.0f; }
        /** The plate's width: 760 in two columns, 1106 in three. */
        [[nodiscard]] float width() const { return 2.0f * (edge + padSide) + columnWidth[0] + columnGap - 1.0f + static_cast<float>(columns - 1) * columnWidth[1]; }
        /** The head's and the foot's width inside the plate: 718 in two columns. */
        [[nodiscard]] float innerWidth() const { return width() - 2.0f * (edge + padSide); }

        /** Two columns where the plate and its shadow fit the board's height, else three, the foot's CPU lines in the
            head then (0.10.1: the lid closed at 471, 467 and 399; never drawn smaller). */
        void fitTo(float boardHeight)
        {
            columns = 2;
            layOut();
            if (height + 11.0f > boardHeight)
            {
                columns = 3;
                layOut();
            }
        }

        /** Places everything for the rows as they show; its height follows. */
        void layOut()
        {
            for (auto* b : allCaps())
                b->setVisible(false);
            for (auto* r : allSays())
                r->setVisible(false);
            shown = items();
            const float colsTop = contentTop + headHeight + headGap;
            std::array<float, 3> y { colsTop, colsTop, colsTop };
            // each row a group named by its label to a screen reader (WP12, TODO 56), its caps and words inside it
            while (groups.size() < shown.size())
            {
                groups.push_back(std::make_unique<RowGroup>());
                addChildComponent(*groups.back());
            }
            for (std::size_t i = 0; i < groups.size(); ++i)
                groups[i]->setVisible(i < shown.size());
            for (std::size_t i = 0; i < shown.size(); ++i)
            {
                auto& item = shown[i];
                auto& at = y[static_cast<std::size_t>(item.column)];
                item.top = at;
                const float rowHeight = (item.says != nullptr ? rowWithSays : rowWithoutSays) + (item.more != nullptr ? moreDown : 0.0f);
                auto& group = *groups[i];
                group.setTitle(item.label);
                group.setBounds(whole({ contentXOf(item.column), at, contentWidthOf(item.column), rowHeight }));
                const auto origin = group.getPosition();
                float x = contentXOf(item.column);
                for (auto* b : item.caps)
                {
                    const float w = capWidth(*b);
                    group.addChildComponent(*b);
                    b->setBounds(whole({ x, at + capsDown, w, capHeight }) - origin);
                    capAreas[b] = { x, at + capsDown, w, capHeight };
                    b->setVisible(true);
                    x += w + capGap;
                }
                if (item.says != nullptr)
                {
                    group.addChildComponent(*item.says);
                    item.says->setBounds(whole({ contentXOf(item.column), at + saysDown, contentWidthOf(item.column), saysHeight }) - origin);
                    item.says->setVisible(true);
                }
                if (item.more != nullptr)
                {
                    group.addChildComponent(*item.more);
                    item.more->setBounds(whole({ contentXOf(item.column), at + saysDown + moreDown, contentWidthOf(item.column), saysHeight }) - origin);
                    item.more->setVisible(true);
                }
                at += rowHeight + rowGap;
            }
            colsBottom = juce::jmax(y[0], y[1], y[2]) - rowGap;
            // the head: the title, the version, the × at the right
            const float closeWidth = capWidth(close);
            closeArea = { contentX + innerWidth() - closeWidth, contentTop, closeWidth, headHeight };
            close.setBounds(whole(closeArea));
            capAreas[&close] = closeArea;
            close.setVisible(true);
            if (columns == 3)
            {
                // the foot's two lines in the head, after the title and "CPU": 1.5 and 13.5 under its top
                footTop = 0.0f;
                height = colsBottom + padBottom + edge;
                cpuX = contentX + std::ceil(widthOf(titleFont(), "Preferences")) + 32.0f;
                const float linesX = cpuX + std::ceil(widthOf(type::silk(), "CPU")) + 10.0f;
                cpuLoad.setBounds(whole({ linesX, contentTop + 1.5f, 718.0f, lineHeight }));
                cpuCores.setBounds(whole({ linesX, contentTop + 13.5f, 718.0f, lineHeight }));
                versionLine.setBounds(whole({ closeArea.getX() - versionGap - versionLineWidth, contentTop + headHeight * 0.5f - versionLineHeight * 0.5f,
                                              versionLineWidth, versionLineHeight }));
            }
            else
            {
                footTop = colsBottom + footGap;
                height = footTop + footHeight + padBottom + edge;
                cpuLoad.setBounds(whole({ contentX, footTop + footLine1, 718.0f, lineHeight }));
                cpuCores.setBounds(whole({ contentX, footTop + footLine2, 718.0f, lineHeight }));
                // 0.34.0 (D662): the version at the foot's right, on "CPU"'s line
                versionLine.setBounds(whole({ contentX + innerWidth() - versionLineWidth, footTop + footLabelDown + 4.75f - versionLineHeight * 0.5f,
                                              versionLineWidth, versionLineHeight }));
            }
            remake();
        }

        void confirm(bool asking)
        {
            confirming = asking;
            layOut();
            owner.resized();
        }

        void poll() override
        {
            bool moved = false; // a switch's state is in the kept image (WP41): made again when one moved
            for (auto* b : allCaps())
                if (b->isVisible())
                    moved = b->refresh() || moved;
            if (moved)
                remake();
            for (auto* r : allSays())
                if (r->isVisible())
                    (void) r->refresh();
            (void) cpuLoad.refresh();
            (void) cpuCores.refresh();
        }

        void paintStill(juce::Graphics& g) override
        {
            const auto& p = skin().colours;
            const juce::Rectangle<float> outline { 0.0f, 0.0f, width(), height };
            kit::drawFloatingBox(g, skin(), outline, std::nullopt, kit::BoxShadow::none, kit::dialogCorner); // D421; WP41's 10 corners; 0.18.0: the soft shadow a FloatShadow draws behind it
            // the head
            const float middle = contentTop + headHeight * 0.5f;
            letter(g, titleFont(), p.ink, "Preferences", contentX, middle);
            close.paintStill(g, closeArea); // 0.34.0 (D662): the version is versionLine's, at the foot
            // the rows
            for (const auto& item : shown)
            {
                letter(g, type::silk(), p.ink, item.label, contentXOf(item.column), item.top + 4.75f);
                for (auto* b : item.caps)
                    b->paintStill(g, capAreas[b]);
            }
            // the further columns' lines, as high as the columns
            const float colsTop = contentTop + headHeight + headGap;
            g.setColour(p.line);
            for (int c = 1; c < columns; ++c)
                g.fillRect(columnX(c), colsTop, 1.0f, colsBottom - colsTop);
            // the foot: its line, "CPU"; in three columns "CPU" in the head, on its first line
            if (columns == 3)
                letter(g, type::silk(), p.dim, "CPU", cpuX, contentTop + 1.5f + lineHeight * 0.5f);
            else
            {
                g.fillRect(contentX, footTop, innerWidth(), 1.0f);
                letter(g, type::silk(), p.dim, "CPU", contentX, footTop + footLabelDown + 4.75f);
            }
        }

        Prefs& owner;
        SynthAudioProcessor& synth;
        CapButton close, save, audio, controller, reset, resetYes, resetNo;
        std::vector<std::unique_ptr<CapButton>> keySize, multi, quality, curve, theme, arcs, size, mcp, clock;
        std::unique_ptr<Readout> audioSays, controllerSays, keysSays, resetSays, multiSays, qualitySays, curveSays, mcpSays, sizeSays, sizeMore, clockSays;
        Readout cpuLoad, cpuCores;
        Readout versionLine; // 0.34.0 (D662): "Version 0.34.0", prefs.version
        std::map<const CapButton*, juce::Rectangle<float>> capAreas;
        std::vector<Item> shown;
        std::vector<std::unique_ptr<RowGroup>> groups; // the rows to a screen reader, pooled
        juce::Rectangle<float> closeArea;
        float height = 400.0f, colsBottom = 0.0f, footTop = 0.0f, cpuX = 0.0f;
        int columns = 2;
        bool withAudio = false, withMcp = false, withClock = false, confirming = false;
    };

    // ---- Preferences -------------------------------------------------------------------------------------------------

    Prefs::Prefs(Section::Context context, SynthAudioProcessor& s, UiMap& names) : synth(s), map(names)
    {
        setVisible(false);
        setMouseClickGrabsKeyboardFocus(false);
        plate = std::make_unique<Plate>(std::move(context), *this);
        addChildComponent(*plate);
        plateShadow = std::make_unique<FloatShadow>(plate->skin(), *plate, 12.0f, kit::dialogCorner); // 0.18.0: the menus' soft shadow
        // the words that change, as the computer and the app have them (D400)
        words.controller = [this]
        {
            const auto& setup = coolsynth::midi::ControllerSetup::instance();
            using Origin = coolsynth::midi::ControllerSetup::Origin;
            // the MiniLab on its driver is a controller too: "None" said otherwise while it drove the panel (0.9.2)
            const juce::String miniLab = synth.getInterfaceModel().hardwareConnected() ? "MiniLab 3 (driver)" : "";
            if (setup.origin() == Origin::none)
                return miniLab.isNotEmpty() ? miniLab : juce::String("None");
            return (setup.origin() == Origin::found ? setup.map().name + " (detected)" : juce::String("Custom mapping"))
                 + (miniLab.isNotEmpty() ? ", " + miniLab : juce::String());
        };
        words.mcp = [this] { return synth.mcpServerStatus ? synth.mcpServerStatus() : juce::String(); };
        words.cpuLoad = [this]
        {
            const auto load = synth.cpuLoad();
            juce::String text = "Load " + juce::String(juce::roundToInt(load.percent[0])) + " %" + dot + "peak "
                                + juce::String(juce::roundToInt(100.0f * load.worstBlock)) + " %";
            if (load.threads > 1)
            {
                text << dot << "workers";
                for (int t = 1; t < load.threads; ++t)
                    text << " " << juce::roundToInt(load.percent[static_cast<std::size_t>(t)]) << " %";
            }
            return text;
        };
        words.cpuCores = []
        {
            const auto& workers = coolsynth::synth::v3::AudioWorkers::instance();
            const auto cpu = workers.cpu();
            return juce::String(cpu.physical) + " cores" + dot + juce::String(cpu.logical) + " threads" + dot + juce::String(workers.workerCount())
                   + (workers.workerCount() == 1 ? " worker thread" : " worker threads");
        };
    }

    Prefs::~Prefs()
    {
        for (auto* b : plate->allCaps())
            map.remove(*b);
        for (auto& group : plate->groups)
            map.remove(*group);
        map.remove(*plate->audioSays);
        map.remove(*plate->sizeSays);
        map.remove(plate->versionLine);
    }

    Section& Prefs::plateSection() noexcept { return *plate; }

    juce::Font Prefs::saysFont() { return screen::sentence(); } // WP41: the designer's hint line, Inter 11 Regular

    void Prefs::show()
    {
        // the app sets its hooks after the panel is made
        plate->withAudio = static_cast<bool>(synth.showAudioSettings);
        plate->withMcp = static_cast<bool>(synth.chooseMcpServer);
        plate->withClock = synth.isApp(); // 0.23.0: in a host the host's tempo is the one
        plate->confirming = false;
        plate->layOut();
        setVisible(true);
        plate->setVisible(true);
        resized();
        toFront(false);
        plate->poll();
        // its controls in the board's map while it shows (WP04: the MCP reaches them). Audio and MIDI, Reset and the MCP
        // server's own On and Off are left out: they open windows or cut the MCP's own connection. Save sound opens the
        // panel's own box since WP10 chunk 8, so it is in.
        std::vector<std::pair<juce::String, CapButton*>> named { { "prefs.close", &plate->close }, { "prefs.controller", &plate->controller },
                                                                 { "prefs.saveSound", &plate->save } };
        const auto& sizes = coolsynth::midi::ControllerSetup::keyboardSizes;
        for (std::size_t i = 0; i < sizes.size(); ++i)
            named.push_back({ "prefs.keyboard." + (sizes[i] == 0 ? juce::String("off") : juce::String(sizes[i])), plate->keySize[i].get() });
        named.push_back({ "prefs.multicore.auto", plate->multi[0].get() });
        named.push_back({ "prefs.multicore.off", plate->multi[1].get() });
        named.push_back({ "prefs.quality.standard", plate->quality[0].get() }); // 0.27.0
        named.push_back({ "prefs.quality.high", plate->quality[1].get() });
        named.push_back({ "prefs.velocity.soft", plate->curve[0].get() });
        named.push_back({ "prefs.velocity.normal", plate->curve[1].get() });
        named.push_back({ "prefs.velocity.hard", plate->curve[2].get() });
        named.push_back({ "prefs.theme.silver", plate->theme[0].get() });   // Ice, listed first (0.11.0); its name kept
        named.push_back({ "prefs.theme.graphite", plate->theme[1].get() }); // Fresh
        named.push_back({ "prefs.valueArcs.on", plate->arcs[0].get() });
        named.push_back({ "prefs.valueArcs.off", plate->arcs[1].get() });
        for (std::size_t i = 0; i < windowSizes.size(); ++i)
            named.push_back({ "prefs.windowSize." + juce::String(windowSizes[i]), plate->size[i].get() });
        if (plate->withClock) // 0.23.0: MIDI clock in
        {
            named.push_back({ "prefs.clock.off", plate->clock[0].get() });
            named.push_back({ "prefs.clock.tempo", plate->clock[1].get() });
            named.push_back({ "prefs.clock.transport", plate->clock[2].get() });
        }
        for (auto& [name, b] : named)
            map.add(name, *b, [b = b] { return "button, " + b->text() + (b->isLit() ? juce::String(" (chosen)") : juce::String()); });
        // the app's sound output, the device or why there is none (U2, D443)
        if (plate->withAudio)
        {
            auto& line = *plate->audioSays;
            map.add("prefs.audio", line, [&line] { return "display, " + line.text(); });
        }
        // 0.34.0 (D662): the version line at the foot, as the About box says it
        map.add("prefs.version", plate->versionLine, [this] { return "text, " + plate->versionLine.text() + " (the build's version, as the About box says it)"; });
        // WINDOW SIZE's two lines, read as one (0.10.1)
        map.add("prefs.windowSize.says", *plate->sizeSays, [this]
        {
            const auto more = plate->sizeMore->text();
            return "display, " + plate->sizeSays->text() + (more.isNotEmpty() ? " " + more : juce::String());
        });
        // its rows as a screen reader's groups (TODO 56): prefs.row.<label>
        for (std::size_t i = 0; i < plate->shown.size() && i < plate->groups.size(); ++i)
        {
            auto& group = *plate->groups[i];
            map.add("prefs.row." + plate->shown[i].label, group, [&group] { return "group, " + group.getTitle(); });
        }
        repaint();
    }

    void Prefs::hide()
    {
        if (! isVisible())
            return;
        plate->confirming = false;
        setVisible(false);
        plate->setVisible(false);
        for (auto* b : plate->allCaps())
            map.remove(*b);
        for (auto& group : plate->groups)
            map.remove(*group);
        map.remove(*plate->audioSays);
        map.remove(*plate->sizeSays);
        map.remove(plate->versionLine);
    }

    void Prefs::resized()
    {
        // centred in the board, on whole pixels; never drawn smaller: two columns where they fit, else three (0.10.1)
        if (isVisible())
            plate->fitTo(static_cast<float>(getHeight()));
        const float x = std::round((static_cast<float>(getWidth()) - plate->width()) * 0.5f);
        const float y = std::round((static_cast<float>(getHeight()) - plate->height) * 0.5f);
        plate->setBounds(whole({ x, y, plate->width(), plate->height + 12.0f }));
    }

    void Prefs::poll()
    {
        if (isVisible())
            plate->poll();
    }

    void Prefs::remake() { plate->remake(); }

    void Prefs::paint(juce::Graphics& g)
    {
        g.fillAll(juce::Colours::black.withAlpha(0.5f)); // the window behind, dimmed (.pwin::before)
    }

    void Prefs::mouseDown(const juce::MouseEvent& e)
    {
        if (! plateArea().contains(e.getEventRelativeTo(getParentComponent()).position))
            hide(); // a click beside the plate
    }

    juce::Rectangle<float> Prefs::plateArea() const
    {
        return juce::Rectangle<float>(plate->width(), plate->height).withPosition(plate->getPosition().toFloat()) + getPosition().toFloat();
    }

    juce::Rectangle<float> Prefs::columnArea(int c) const
    {
        const float colsTop = contentTop + headHeight + headGap;
        return juce::Rectangle<float>(Plate::columnX(c), colsTop, columnWidth[c == 0 ? 0 : 1], plate->colsBottom - colsTop) + plateArea().getPosition();
    }

    std::vector<Prefs::Row> Prefs::rows() const
    {
        std::vector<Row> out;
        const auto origin = plateArea().getPosition();
        for (const auto& item : plate->shown)
        {
            Row r;
            r.label = item.label;
            r.column = item.column;
            juce::Rectangle<float> area(Plate::contentXOf(item.column), item.top, 0.0f, rowWithoutSays);
            for (auto* b : item.caps)
                area = area.getUnion(plate->capAreas.at(b));
            if (item.says != nullptr)
            {
                area = area.getUnion({ Plate::contentXOf(item.column), item.top + saysDown, Plate::contentWidthOf(item.column), rowWithSays - saysDown });
                r.says = HintLine::fitted(item.says->text(), saysFont(), static_cast<float>(item.says->getWidth()));
            }
            r.area = area + origin;
            out.push_back(r);
        }
        return out;
    }

    juce::StringArray Prefs::footLines() const { return { plate->cpuLoad.text(), plate->cpuCores.text() }; }

    juce::String Prefs::versionShown() const { return plate->versionLine.text(); }

    juce::Rectangle<float> Prefs::versionArea() const { return plate->versionLine.getBounds().toFloat() + plateArea().getPosition(); }

    bool Prefs::confirmingReset() const noexcept { return plate->confirming; }
}
