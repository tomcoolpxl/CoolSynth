#include "plugin/panel/PlayStrip.h"

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Trace.h"
#include "synth/v3/LiveTap.h"
#include "presets/FactoryPresets.h"

/*
    Layout, in design pixels, read off coolsynth-etched-window.html, state "Lid closed", width 1280, through the page's
    own DOM (getBoundingClientRect at a device pixel ratio of 1). Everything is where the drawing has it. The drawing's
    frame is 614.34 high and the board 614 (ViewState rounds it): the knobs' section ends at 324 for the drawing's
    324.34 (its bottom padding 0.34 shorter), so the sections under it sit 0.34 higher than the drawing's.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        using coolsynth::controls::Knob;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String editedWords(" (edited)"); // after an edited sound's name (D421)

        // The top bar (.tb): y 1 to 47, its rule at 46. Every cap and well on whole pixels, 10 to 36 (the drawing's 10.5 to
        // 36.5, which smeared each 1 px edge over two rows), and every text's capitals on their middle, 23 (D406).
        constexpr float barTop = 10.0f, barHeight = 26.0f, barMiddle = barTop + barHeight * 0.5f, inBar = barMiddle - barTop;
        const juce::Rectangle<float> previousArea { 151.0f, barTop, 22.0f, barHeight };
        const juce::Rectangle<float> nameArea { 181.0f, barTop, 230.0f, barHeight };
        const juce::Rectangle<float> nextArea { 419.0f, barTop, 22.0f, barHeight };
        constexpr float roomX = 449.0f;
        // GAP (WP04 question): the drawing's Arp button (60 wide, before the tempo) is not in this package; its place stays empty
        constexpr float arpWidth = 60.0f, tempoWidth = 85.0f;
        const juce::Rectangle<float> prefsArea { 1204.0f, barTop, 59.0f, barHeight };
        constexpr float barGap = 8.0f; // the top bar's gap between its parts (.tb), between every two of them

        // Panic (D404): the kit's cap as Prefs is, the bar's gap before Prefs. As the drawing's flex row would place it,
        // the parts before it (the load, the tempo, the Arp button's empty place) move left, and the room line has as
        // much less room. The load's room is as wide as "CPU 100%", its widest, and its reading stands at the room's
        // right, so the gap before Panic stays 8 at every reading (D406). Measured at first use, when the fonts are there.
        float panicWidth()
        {
            static const float w = std::round(prefsArea.getWidth() - widthOf(type::cap(), "PREFS") + widthOf(type::cap(), "PANIC"));
            return w;
        }
        juce::Rectangle<float> panicArea() { return { prefsArea.getX() - barGap - panicWidth(), barTop, panicWidth(), barHeight }; }
        juce::Rectangle<float> loadArea()
        {
            static const float w = std::max(44.0f, std::ceil(widthOf(type::silk(), "CPU 100%")));
            return { panicArea().getX() - barGap - w, barTop, w, barHeight };
        }
        // the voices sounding of the most allowed (D404, D406): its room as wide as "88/88 voices"; it stands 8 before the
        // CPU reading, the room it does not need between it and the tempo
        float voicesWidth()
        {
            static const float w = std::ceil(widthOf(type::silk(), "88/88 VOICES"));
            return w;
        }
        juce::Rectangle<float> tempoArea() { return { loadArea().getX() - barGap - voicesWidth() - barGap - tempoWidth, barTop, tempoWidth, barHeight }; }
        juce::Rectangle<float> roomArea() { return { roomX, barTop, tempoArea().getX() - barGap - arpWidth - barGap - roomX, barHeight }; }
        // The glass (.gx) in its section (y 47 to 180, its rule at 179): 1246 wide, ending on the panel's right line 1263
        // with Prefs, the lid's button and the rows (D406)
        const juce::Rectangle<float> glassArea { 17.0f, 57.0f, 1246.0f, 112.0f };
        // The knobs' section (y 180 to 324, its rule at 323), as coolsynth-etched-additions.html section 2 "Aligned" lays
        // it out (D406): Macros and Always on the same lines, one label line, one plate top and bottom (on whole pixels,
        // the page's 209.5 to 313.34), the knobs standing on one line so their names and values share theirs; Always
        // with seven knobs, its plate 13 inside each side as the Macros plate is; the lid's button centred on the plates.
        constexpr float wordMiddle = 194.0f, plateTop = 209.0f, plateHeight = 104.0f;
        const juce::Rectangle<float> macroStripArea { 17.0f, plateTop, 644.0f, plateHeight };
        const juce::Rectangle<float> alwaysStripArea { 673.0f, plateTop, 398.0f, plateHeight };
        constexpr float macroX = 37.0f, macroStep = 78.0f, macroY = plateTop + 11.0f, macroSize = 58.0f;
        constexpr float alwaysX = 688.0f, alwaysStep = 54.0f, alwaysSize = 44.0f, alwaysY = macroY + macroSize - alwaysSize;
        constexpr int alwaysCount = 7;
        // The lid's button, right-aligned on 1263 (.cap2.big), its middle on the plates': "Open the lid ▾" with the lid
        // closed, "Close the lid ▴" open; whole widths of the page's 147.55 and 154.09
        constexpr float lidHeight = 40.0f, lidTop = plateTop + (plateHeight - lidHeight) * 0.5f;
        const juce::Rectangle<float> lidClosedArea { 1263.0f - 148.0f, lidTop, 148.0f, lidHeight };
        const juce::Rectangle<float> lidOpenArea { 1263.0f - 155.0f, lidTop, 155.0f, lidHeight };

        // The glass's drawing (picture() in the drawing's script), in the glass's own coordinates
        constexpr float gw = 132.0f, gh = 26.0f, ya = 8.0f, yb = 60.0f, mid = 16.0f + gh / 2.0f, glassH = 112.0f;
        constexpr std::array<float, 4> columnX { 44.0f, 204.0f, 364.0f, 524.0f };
        constexpr float jx = 524.0f + gw + 26.0f, fx = jx + 46.0f, fy = (ya + yb) / 2.0f, mx = fx + 320.0f + 14.0f;
        constexpr int maxColumns = 4, maxEffects = 2;

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        // The "Out" meter (WP08, D387): it rises at once and falls at a steady rate, with no held peak mark.
        // The rate: 20 dB in 1.7 s, the return time of the IEC 60268-10 Type I peak meter (20 dB in 1.7 +/- 0.3 s;
        // Wikipedia, "Peak programme meter")
        constexpr float meterFallDbPerSecond = 20.0f / 1.7f;
        // The scale (D397): the ten lower cells lit from these levels, finer near the top; the two red ones only while the
        // clip works.
        // Volume's turn (D406): the master volume's travel, then the boost's above it, as InterfaceModel's fader 4
        constexpr float boostShare = coolsynth::ui::InterfaceModel::masterBoostTravel, volumeTurn = 1.0f + boostShare, maxBoost = 12.0f;
        constexpr std::array<float, 10> meterCellDb { -60.0f, -48.0f, -36.0f, -24.0f, -18.0f, -12.0f, -9.0f, -6.0f, -3.0f, -1.0f };
    }

    /** The meter's lit cells (the drawing's: 0 to 7 green, 8 and 9 amber, 10 and 11 red), over the glass's unlit ones;
        it paints only when a column's lit cells or the clip's change. */
    class PlayStrip::Meter final : public juce::Component
    {
    public:
        explicit Meter(PlayStrip& s) : strip(s) { setInterceptsMouseClicks(false, false); }

        std::array<float, 2> shownDb { -100.0f, -100.0f };
        std::array<int, 2> lit {};
        bool clipLit = false;

        void show(float left, float right, bool clipped, double now)
        {
            const float seconds = lastAt < 0.0 ? 0.0f : static_cast<float>(std::max(0.0, now - lastAt));
            lastAt = now;
            const std::array<float, 2> peaks { left, right };
            std::array<int, 2> cells {};
            for (std::size_t c = 0; c < 2; ++c)
            {
                // at once up, down at the steady rate
                const float db = juce::Decibels::gainToDecibels(std::abs(peaks[c]), -100.0f);
                shownDb[c] = std::max(db, std::max(-100.0f, shownDb[c] - meterFallDbPerSecond * seconds));
                for (int i = 0; i < 10; ++i)
                    if (shownDb[c] >= meterCellDb[static_cast<std::size_t>(i)])
                        cells[c] = i + 1;
            }
            if (cells == lit && clipped == clipLit)
                return;
            lit = cells;
            clipLit = clipped;
            strip.repaints().ask(*this);
        }

        void paint(juce::Graphics& g) override
        {
            const auto o = juce::Point<float>(glassArea.getX() + mx, glassArea.getY() + glassH - 14.0f) - getPosition().toFloat();
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 12; ++i)
                {
                    const bool on = i < 10 ? i < lit[static_cast<std::size_t>(c)] : clipLit;
                    if (! on)
                        continue;
                    g.setColour(juce::Colour(i > 9 ? 0xffff5a45u : i > 7 ? 0xffffb35cu : 0xff58e06au));
                    g.fillRoundedRectangle(o.x + 20.0f * static_cast<float>(c), o.y - 7.0f * static_cast<float>(i), 15.0f, 5.0f, 1.0f);
                }
        }

    private:
        PlayStrip& strip;
        double lastAt = -1.0;
    };

    PlayStrip::PlayStrip(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), synth(s), model(m), map(names), actions(std::move(a)),
          previous(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9")), false),
          next(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")), false),
          prefs(skin(), repaints(), "Prefs", false),
          panic(skin(), repaints(), "Panic", false),
          lid(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Open the lid \xe2\x96\xbe")), true, true),
          name(repaints(), [this] { return nameShown(); },
               [this](juce::Graphics& g, const juce::String& text)
               {
                   // .well.name: the name, then a small arrow (.well i, 6 after it). An edited sound's name ends in
                   // "(edited)" in the name's own lettering (D421, way B of coolsynth-etched-questions-4.html?q=1): the
                   // name is cut to its 200 as before, and the words stay whole after it.
                   const auto font = type::wellName();
                   const bool edited = text.endsWith(editedWords);
                   const auto plain = edited ? text.dropLastCharacters(editedWords.length()) : text;
                   const float room = 200.0f - (edited ? widthOf(font, editedWords) : 0.0f);
                   letterCaps(g, font, skin().colours.wellName, plain, 11.0f, inBar, room);
                   float w = std::min(room, widthOf(font, plain));
                   if (edited && widthOf(font, plain) > room)
                   {
                       juce::GlyphArrangement cut; // as JUCE cuts the name to its room: the words follow its last letter
                       cut.addCurtailedLineOfText(font, plain, 0.0f, 0.0f, room, false);
                       w = cut.getNumGlyphs() > 0 ? cut.getBoundingBox(0, -1, true).getRight() : 0.0f;
                   }
                   if (edited)
                   {
                       letterCaps(g, font, skin().colours.wellName, editedWords, 11.0f + w, inBar);
                       w += widthOf(font, editedWords);
                   }
                   triangle(g, skin().colours.wellUnit, { 11.0f + w + 6.0f + 4.67f, inBar }, 10.0f, true);
               }),
          room(repaints(), [this] { return roomNow(); },
               [this](juce::Graphics& g, const juce::String& text) { letterCaps(g, type::silk(), skin().colours.dim, text.toUpperCase(), 0.0f, inBar); }),
          tempo(repaints(), [this] { return juce::String(synth.tempoBpm(), 1); },
                [this](juce::Graphics& g, const juce::String& text)
                {
                    // .well: the number, then its unit 6 after it on the number's baseline (D406)
                    const auto font = type::wellNumber();
                    letterCaps(g, font, skin().colours.wellInk, text, 11.0f, inBar);
                    letterOnBaseline(g, type::wellUnit(), skin().colours.wellUnit, "BPM", 11.0f + widthOf(font, text) + 6.0f, inBar + capHeightOf(font) * 0.5f);
                }),
          voices(repaints(), [this] { return juce::String(synth.voicesPlaying()) + "/" + juce::String(synth.voiceLimit()) + " voices"; },
                 [this](juce::Graphics& g, const juce::String& text)
                 {
                     letterCaps(g, type::silk(), skin().colours.dim, text.toUpperCase(), 0.0f, inBar, static_cast<float>(voices.getWidth()), juce::Justification::centredRight);
                 }),
          load(repaints(), [this] { return "CPU " + juce::String(juce::roundToInt(synth.cpuLoad().percent[0])) + "%"; },
               [this](juce::Graphics& g, const juce::String& text)
               {
                   // at its room's right, so the gap before Panic is the bar's 8 (D406); in the lettering's ink, yellow from
                   // 60 % and red from 90 %, the page's darker pair on silver (D406)
                   const int percent = text.retainCharacters("0123456789").getIntValue();
                   letterCaps(g, type::silk(), cpuColour(skin().colours, percent), text.toUpperCase(), 0.0f, inBar, static_cast<float>(load.getWidth()), juce::Justification::centredRight);
               })
    {
        previous.square = next.square = true;
        // The buttons step to the sound before or after the playing sound in its room (D377), loaded as a click on its
        // row would
        previous.onClick = [this] { model.stepSound(-1); if (actions.changed) actions.changed(); };
        next.onClick = [this] { model.stepSound(1); if (actions.changed) actions.changed(); };
        prefs.onClick = [this] { if (actions.showPrefs) actions.showPrefs(); };
        panic.onClick = [this] { synth.requestPanic(); }; // every sound ends at once, its tails too (D404)
        lid.lit = [this] { return synth.getViewState().lidOpen; };
        lid.onClick = [this]
        {
            trace("the lid's button clicked");
            if (actions.toggleLid)
                actions.toggleLid();
        };
        previous.setHelpText("Previous sound" + dot + "click");
        next.setHelpText("Next sound" + dot + "click");
        prefs.setHelpText("Preferences" + dot + "click");
        panic.setHelpText("Panic: all sound off" + dot + "click");
        name.setHint([this] { return "Sound: " + nameShown(); });
        room.setHint([] { return "Room" + dot + "kind" + dot + "layers"; });
        tempo.setHint([this] { return "Tempo: " + juce::String(synth.tempoBpm(), 1) + " BPM"; });
        voices.setHint([this] { return "Voices: " + juce::String(synth.voicesPlaying()) + "/" + juce::String(synth.voiceLimit()); });
        load.setHint([this] { return "CPU load: " + juce::String(juce::roundToInt(synth.cpuLoad().percent[0])) + " %" + dot + "click: Preferences"; });
        // a click on the load opens Preferences, as the old screen's did (D191, D399)
        load.setOnClick([this] { if (actions.showPrefs) actions.showPrefs(); });

        for (auto* b : { &previous, &next, &prefs, &panic, &lid })
            addAndMakeVisible(*b);
        for (auto* r : { &name, &room, &tempo, &voices, &load })
            addAndMakeVisible(*r);
        previous.setBounds(whole(previousArea));
        next.setBounds(whole(nextArea));
        prefs.setBounds(whole(prefsArea));
        showLid(synth.getViewState().lidOpen);
        name.setBounds(whole(nameArea));
        room.setBounds(whole(roomArea()));
        tempo.setBounds(whole(tempoArea()));
        load.setBounds(whole(loadArea()));
        placeVoices();
        panic.setBounds(whole(panicArea()));

        for (int i = 0; i < 8; ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), macroSize, true);
            knob->showsIdle = true; // D404
            knob->band = skin().colours.macro[static_cast<std::size_t>(i)];
            knob->setBounds(whole(Knob::boxOf({ macroX + macroStep * static_cast<float>(i), macroY }, macroSize)));
            // 1 to 4 stand where the old panel's knobs 1 to 4 did; 5 to 8 have no such place, so their menu learns
            // the macro itself (D380)
            if (i < 4)
                knob->onMenu = [this, i] { if (actions.learnMenu) actions.learnMenu(i + 1, *macros[static_cast<std::size_t>(i)]); };
            else
                knob->onMenu = [this, i]
                {
                    auto& k = *macros[static_cast<std::size_t>(i)];
                    if (actions.learnSettingMenu && k.parameter() != nullptr)
                        actions.learnSettingMenu(k.parameter()->getParameterID(), k.name, k);
                };
            addAndMakeVisible(*knob);
            macros[static_cast<std::size_t>(i)] = std::move(knob);
        }
        // Always (D404, D406): Glide, Brightness, Space, then the three volumes a controller's faders 1 to 3 move and
        // Volume, the Master fader with its boost above 0 dB
        static const char* const alwaysNames[] { "Glide", "Brightness", "Space", "Layer A", "Layer B", "Effects", "Volume" };
        // the old panel's places their MIDI learn takes: knobs 6 to 8, the faders 1 to 3 (10 to 12), the Master fader (9)
        static constexpr int learnPlaces[] { 6, 7, 8, 10, 11, 12, 9 };
        for (int j = 0; j < alwaysCount; ++j)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), alwaysSize, false);
            knob->showsIdle = true; // D404: Glide on an empty layer
            knob->name = alwaysNames[j];
            knob->bandFrom = j == 1 || j == 2 ? 0.5f : 0.0f; // Brightness and Space have a middle (the drawing's bi)
            knob->setBounds(whole(Knob::boxOf({ alwaysX + alwaysStep * static_cast<float>(j), alwaysY }, alwaysSize)));
            knob->onMenu = [this, j] { if (actions.learnMenu) actions.learnMenu(learnPlaces[j], *always[static_cast<std::size_t>(j)]); };
            addAndMakeVisible(*knob);
            always[static_cast<std::size_t>(j)] = std::move(knob);
        }
        always[6]->travel = volumeTravel();
        bindKnobs();

        map.add("playStrip", *this);
        map.add("sound.previous", previous, [] { return juce::String("button, the sound before"); });
        map.add("sound.name", name, [this] { return "display, " + name.text(); });
        map.add("sound.next", next, [] { return juce::String("button, the sound after"); });
        map.add("sound.room", room, [this] { return "display, " + room.text(); });
        map.add("tempo", tempo, [this] { return "display, " + tempo.text() + " BPM"; });
        map.add("voices", voices, [this] { return "display, " + voices.text(); });
        map.add("load", load, [this] { return "display, " + load.text(); });
        map.add("prefs", prefs, [] { return juce::String("button, opens Preferences"); });
        map.add("play.panic", panic, [] { return juce::String("button, ends every sound at once, tails too"); });
        for (int i = 0; i < 8; ++i)
        {
            auto& k = *macros[static_cast<std::size_t>(i)];
            map.add("macro." + juce::String(i + 1), k, [&k] { return "knob, " + k.name + (k.hasSetting() ? " = " + k.valueText() : juce::String(" (no setting)")); });
        }
        static const char* const alwaysIds[] { "glide", "brightness", "space", "volumeA", "volumeB", "volumeFx", "volume" };
        for (int j = 0; j < alwaysCount; ++j)
        {
            auto& k = *always[static_cast<std::size_t>(j)];
            map.add(alwaysIds[j], k, [&k] { return "knob, " + k.name + " = " + k.valueText(); });
        }
        map.add("lid", lid, [this]
        {
            return juce::String("button, ") + (lid.isLit() ? "the lid open, lit (a click closes it)" : "the lid closed, unlit (a click opens it)");
        });

        picture = pictureNow();
        poll();

        // the "Out" meter's lit cells over the glass's unlit ones (WP08)
        meter = std::make_unique<Meter>(*this);
        addAndMakeVisible(*meter);
        meter->setBounds(whole({ glassArea.getX() + mx, glassArea.getY() + glassH - 14.0f - 7.0f * 11.0f, 35.0f, 82.0f }));
        map.add("meter.out", *meter, [this] { return meterSays(); });
    }

    PlayStrip::~PlayStrip()
    {
        if (meter != nullptr)
            map.remove(*meter);
    }

    void PlayStrip::showLive(const coolsynth::synth::v3::LiveFrame& frame, double secondsNow)
    {
        meter->show(frame.outputPeakLeft, frame.outputPeakRight, frame.outputClipped != 0, secondsNow);
    }

    std::array<int, 2> PlayStrip::meterCells() const { return meter->lit; }
    bool PlayStrip::meterClipLit() const { return meter->clipLit; }

    juce::String PlayStrip::meterSays() const
    {
        const auto db = [](float d) { return d <= -99.0f ? juce::String("silent") : juce::String(d, 1) + " dB"; };
        return "meter, Out: left " + db(meter->shownDb[0]) + " (" + juce::String(meter->lit[0]) + " cells), right " + db(meter->shownDb[1]) + " ("
               + juce::String(meter->lit[1]) + " cells), the clip's cells " + (meter->clipLit ? "lit" : "dark");
    }

    juce::Rectangle<float> PlayStrip::lidArea() const { return lidShownOpen ? lidOpenArea : lidClosedArea; }

    void PlayStrip::showLid(bool open)
    {
        lidShownOpen = open;
        lid.setText(juce::String(juce::CharPointer_UTF8(open ? "Close the lid \xe2\x96\xb4" : "Open the lid \xe2\x96\xbe")));
        lid.setHelpText((open ? juce::String("Close lid: back to the sound list") : juce::String("Open lid: edit layers and modulation"))
                        + dot + "click");
        lid.setBounds(whole(lidArea()));
        lid.refresh();
    }

    std::vector<Knob*> PlayStrip::knobs() const
    {
        std::vector<Knob*> all;
        for (const auto& k : macros)
            all.push_back(k.get());
        for (const auto& k : always)
            all.push_back(k.get());
        return all;
    }

    void PlayStrip::bindKnobs()
    {
        auto& state = synth.getValueTreeState();
        // The sound's 8 macros (D375, D380), named as Home's two Macros pages name them: the sound's own names, else
        // the roles on 1 to 4. A macro with no name that no routing of either layer reads is the drawing's "Free" knob,
        // faint, with no number. A macro a routing reads but the sound does not name has its plain name, "Macro 5"
        // (D401).
        const std::array<coolsynth::ui::Page, 2> pages { model.livePageAt(coolsynth::ui::InterfaceModel::macrosPage),
                                                         model.livePageAt(coolsynth::ui::InterfaceModel::moreMacrosPage) };
        for (int i = 0; i < 8; ++i)
        {
            auto& k = *macros[static_cast<std::size_t>(i)];
            k.band = skin().colours.macro[static_cast<std::size_t>(i)];
            const auto& page = pages[static_cast<std::size_t>(i / 4)];
            const bool named = synth.macroNames()[static_cast<std::size_t>(i)].isNotEmpty();
            const bool free = ! named && ! synth.layerReadsMacro(0, i) && ! synth.layerReadsMacro(1, i);
            auto* p = free ? nullptr : state.getParameter(page.ids[static_cast<std::size_t>(i % 4)]);
            const auto& label = page.labels[static_cast<std::size_t>(i % 4)];
            k.name = p == nullptr ? juce::String("Free") : (label.isNotEmpty() ? label : "Macro " + juce::String(i + 1));
            if (p == nullptr)
                k.describe = [i] { return "Macro " + juce::String(i + 1) + ": not assigned"; };
            else
                k.describe = nullptr;
            k.bind(p);
        }
        const auto part = model.part() == 1 ? pv::Part::b : pv::Part::a;
        always[0]->bind(state.getParameter(pv::voiceParameterId(part, "glide")));
        always[1]->bind(state.getParameter(coolsynth::parameters::ids::brightness));
        always[2]->bind(state.getParameter(coolsynth::parameters::ids::space));
        always[3]->bind(state.getParameter(coolsynth::parameters::ids::volumeA));
        always[4]->bind(state.getParameter(coolsynth::parameters::ids::volumeB));
        always[5]->bind(state.getParameter(coolsynth::parameters::ids::volumeFx));
        always[6]->bind(state.getParameter(coolsynth::parameters::ids::volumeMaster));
        for (int j = 0; j < alwaysCount; ++j)
            always[static_cast<std::size_t>(j)]->band = skin().colours.valueBand;
        for (auto* k : knobs())
        {
            k->setTitle(k->name);
            k->setHelpText(k->hint());
        }
    }

    Knob::Travel PlayStrip::volumeTravel()
    {
        auto& state = synth.getValueTreeState();
        auto* master = state.getParameter(coolsynth::parameters::ids::volumeMaster);
        auto* boost = state.getParameter(coolsynth::parameters::ids::masterBoost);
        Knob::Travel t;
        if (master == nullptr || boost == nullptr)
            return t;
        const auto boostDb = [boost] { return boost->convertFrom0to1(boost->getValue()); };
        t.position = [master, boostDb] { return (master->getValue() + boostShare * boostDb() / maxBoost) / volumeTurn; };
        t.text = [master, boostDb]
        {
            const float db = boostDb();
            return db > 0.0f ? "+" + juce::String(db, 1) + " dB" : master->getCurrentValueAsText();
        };
        t.moveTo = [this, master, boost](float at)
        {
            // below the top no boost; above it the master at its top (D225: what the knob shows is what plays)
            const float travel = at * volumeTurn;
            model.dragTo(*master, std::min(1.0f, travel));
            model.dragTo(*boost, boost->convertTo0to1(travel > 1.0f ? maxBoost * (travel - 1.0f) / boostShare : 0.0f));
        };
        t.fromText = [master](const juce::String& typed) -> std::optional<float>
        {
            const auto number = typed.retainCharacters("+-.0123456789");
            if (number.isEmpty())
                return std::nullopt;
            const float db = number.getFloatValue();
            if (db > 0.0f)
                return (1.0f + boostShare * std::min(maxBoost, db) / maxBoost) / volumeTurn;
            return master->getValueForText(typed) / volumeTurn;
        };
        t.gesture = { master, boost };
        t.resetTo = 1.0f / volumeTurn; // the top, 0 dB
        t.mark = 1.0f / volumeTurn;    // 0 dB at four fifths of the turn, marked on the ring
        return t;
    }

    juce::String PlayStrip::nameShown() const
    {
        // an edited sound: "Supersaw (edited)", the words of the sound list's Undo row (D421)
        return synth.getPatchName() + (synth.isPatchDirty() ? editedWords : juce::String());
    }

    juce::String PlayStrip::roomNow() const
    {
        // The line ends with the layer mode (D406, the additions page's "Main Stage · Lead · Stack", "Velocity split
        // 64"). A sound of one layer has no mode to show: its line ends after its kind, "Workshop · Lead" (D414). An
        // edited sound says so after its name, not here (D421).
        juce::StringArray parts;
        if (const int p = synth.playingFactoryProgram(); p >= 0 && p < coolsynth::presets::getFactoryPresetCount())
        {
            const auto& preset = coolsynth::presets::getFactoryPreset(p);
            parts.add(preset.category);
            if (preset.kind.isNotEmpty())
                parts.add(preset.kind);
        }
        else if (synth.playingMySound() != juce::File())
            parts.add("My Sounds");
        const int layers = (model.layerEmpty(0) ? 0 : 1) + (model.layerEmpty(1) ? 0 : 1);
        if (layers == 2)
        {
            auto mode = model.layerModeText(); // "STACK", "SPLIT", "VELOCITY 64"
            if (mode.startsWith("VELOCITY"))
                mode = "Velocity split" + mode.fromFirstOccurrenceOf("VELOCITY", false, false);
            else
                mode = mode.substring(0, 1) + mode.substring(1).toLowerCase();
            parts.add(mode);
        }
        else if (layers == 0)
            parts.add("0 layers");
        return parts.joinIntoString(dot);
    }

    PlayStrip::Picture PlayStrip::pictureNow() const
    {
        Picture now;
        for (int layer = 0; layer < 2; ++layer)
        {
            if (model.layerEmpty(layer))
                continue;
            auto& row = now.layers[static_cast<std::size_t>(layer)];
            for (int section = 0; section < 2; ++section)
                for (const auto& slot : model.slotsOf(section, layer))
                    if (! slot.empty)
                        row.push_back({ slot.code, slot.typeName, section });
            // GAP (WP04 question): the layer's inserts (I1 to I6) are not printed: the drawing's sound has none
            row.push_back({ {}, "Amp", 3 });
        }
        const auto effects = model.slotsOf(3, 0);
        for (std::size_t i = 6; i < effects.size(); ++i) // F1 to F6, the chain at the end
            if (! effects[i].empty)
                now.effects.push_back({ effects[i].code, effects[i].typeName, 2 });
        return now;
    }

    juce::Colour PlayStrip::cpuColour(const kit::Palette& c, int percent)
    {
        return percent >= 90 ? (c.light ? juce::Colour(0xffc41e0eu) : c.lampOn)
             : percent >= 60 ? (c.light ? juce::Colour(0xff8a5a00u) : c.filter) : c.ink;
    }

    void PlayStrip::placeVoices()
    {
        // 8 before the CPU reading's first letter, whatever its width (D406: the bar's gaps stay 8)
        const float right = static_cast<float>(load.getRight()) - std::ceil(widthOf(type::silk(), load.text().toUpperCase())) - barGap;
        voices.setBounds(whole({ right - voicesWidth(), barTop, voicesWidth(), barHeight }));
    }

    juce::String PlayStrip::says() const
    {
        return name.text() + dot + room.text() + dot + tempo.text() + " BPM" + dot + voices.text() + dot + load.text();
    }

    juce::String PlayStrip::pictureSays() const
    {
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
        juce::StringArray lines;
        for (int layer = 0; layer < 2; ++layer)
        {
            juce::StringArray blocks;
            for (const auto& b : picture.layers[static_cast<std::size_t>(layer)])
                blocks.add((b.code.isNotEmpty() ? b.code + " " : juce::String()) + b.name);
            lines.add(juce::String(layer == 0 ? "A" : "B") + ": " + (blocks.isEmpty() ? juce::String("empty") : blocks.joinIntoString(arrow)));
        }
        juce::StringArray effects;
        for (const auto& b : picture.effects)
            effects.add(b.code + " " + b.name);
        lines.add("the end: " + (effects.isEmpty() ? juce::String("no effects") : effects.joinIntoString(arrow)) + arrow + "Out");
        return lines.joinIntoString("; ");
    }

    void PlayStrip::lookAgain()
    {
        // "Look again" (WP03's structure epoch): rebinds the knobs (another layer, another sound's macro names) and
        // makes the kept image again only when what is printed changed
        bindKnobs();
        auto now = pictureNow();
        std::array<juce::String, 8> names;
        for (int i = 0; i < 8; ++i)
            names[static_cast<std::size_t>(i)] = macros[static_cast<std::size_t>(i)]->name + (macros[static_cast<std::size_t>(i)]->hasSetting() ? "" : "\x01");
        if (now != picture || names != shownNames)
        {
            picture = std::move(now);
            shownNames = names;
            remake();
        }
        readValues();
        poll();
    }

    void PlayStrip::readValues()
    {
        bool idleMoved = false;
        for (auto* k : knobs())
        {
            if (k->refresh())
                k->setHelpText(k->hint());
            idleMoved = k->takeIdleChange() || idleMoved;
        }
        if (idleMoved)
            remake(); // an idle knob's still part is pale (D404)
    }

    void PlayStrip::poll()
    {
        name.refresh();
        room.refresh();
        tempo.refresh();
        if (load.refresh())
            placeVoices();
        voices.refresh();
        if (synth.getViewState().lidOpen != lidShownOpen)
        {
            showLid(synth.getViewState().lidOpen); // its words and width are in the kept image
            remake();
        }
        lid.refresh();
    }

    void PlayStrip::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        paintPanel(g);
        // the top bar: the logo, the buttons, the displays' glass
        {
            const auto font = type::logo();
            letterCaps(g, font, p.ink, "COOL", 17.0f, barMiddle);
            letterCaps(g, font, p.source, "SYNTH", 17.0f + widthOf(font, "COOL"), barMiddle);
        }
        previous.paintStill(g, previousArea);
        next.paintStill(g, nextArea);
        prefs.paintStill(g, prefsArea);
        panic.paintStill(g, panicArea());
        kit::drawWell(g, skin(), nameArea);
        kit::drawWell(g, skin(), tempoArea());
        paintRule(g, 46.0f);

        paintGlass(g, glassArea);
        paintRule(g, 179.0f);

        // the knobs: the strips, each knob's still part and name, the lid's button
        letter(g, type::silk(), p.dim, "MACROS", 17.0f, wordMiddle);
        letter(g, type::silk(), p.dim, "ALWAYS", 673.0f, wordMiddle);
        kit::drawPlate(g, skin(), macroStripArea, false, true);
        kit::drawPlate(g, skin(), alwaysStripArea, false, true);
        for (auto* k : knobs())
        {
            const auto at = k->getBounds().toFloat();
            const auto stillPart = [&]
            {
                kit::drawKnobStill(g, skin(), at.getPosition() + k->centre(), k->look());
                if (k->travel.has_value() && k->travel->mark >= 0.0f) // Volume's 0 dB (D406)
                    kit::drawKnobMark(g, skin(), at.getPosition() + k->centre(), k->look(), k->travel->mark);
                g.setColour(p.ink);
                g.setFont(Knob::nameFont());
                // centred under the knob, past its box when longer (CSS lets .kn run over: "Brightness")
                kit::shapedText(g, k->name.toUpperCase(), (k->nameArea() + at.getPosition()).expanded(20.0f, 0.0f), juce::Justification::centred, false);
            };
            if (k->hasSetting() && k->idle())
            {
                // an idle knob (D404): its still part pale, as the free knob's; it draws its moving part pale itself
                g.beginTransparencyLayer(Knob::idleOpacity);
                stillPart();
                g.endTransparencyLayer();
            }
            else if (k->hasSetting())
                stillPart();
            else
            {
                // the drawing's free knob: the whole of it at 40 %, its pointer too (it never moves: all of it is kept)
                g.beginTransparencyLayer(0.4f);
                stillPart();
                kit::drawKnobMoving(g, skin(), at.getPosition() + k->centre(), { k->look().size, 0.0f, k->band, true, 0.0f }, {}, {});
                g.endTransparencyLayer();
            }
        }
        lid.paintStill(g, lidArea());
        paintRule(g, 323.0f);
    }

    void PlayStrip::paintGlass(juce::Graphics& g, juce::Rectangle<float> glass) const
    {
        // The live picture as picked ("reading A" of coolsynth-etched-glass.html, in the whole window): a dark glass,
        // a patch of screen under each trace and the meter, everything printed on it with its shadow, a sheen. The
        // crisp shadows give it the light line under it; its inset edge lies under the glass's own drawing.
        const auto& p = skin().colours;
        kit::noteDrawn("glass", glass);
        g.setColour(juce::Colours::white.withAlpha(p.glassLine));
        g.fillRoundedRectangle(glass.translated(0.0f, 1.0f), 5.0f);
        g.setColour(p.glassGround);
        g.fillRoundedRectangle(glass, 5.0f);

        juce::Graphics::ScopedSaveState clip(g);
        juce::Path round;
        round.addRoundedRectangle(glass, 5.0f);
        g.reduceClipRegion(round);
        const auto o = glass.getPosition();
        // under the glass: the patches of screen, left unlit in this package (the live pass comes with WP08)
        g.setColour(p.glassScreen);
        const auto patch = [&](float x, float y) { g.fillRoundedRectangle(o.x + x - 6.0f, o.y + y + 12.0f, gw + 12.0f, gh + 11.0f, 3.0f); };
        for (int layer = 0; layer < 2; ++layer)
            for (std::size_t i = 0; i < picture.layers[static_cast<std::size_t>(layer)].size() && i < maxColumns; ++i)
                patch(columnX[i], layer == 0 ? ya : yb);
        for (std::size_t i = 0; i < picture.effects.size() && i < maxEffects; ++i)
            patch(fx + 160.0f * static_cast<float>(i), fy);
        g.fillRoundedRectangle(o.x + mx - 5.0f, o.y + 20.0f, 45.0f, glassH - 26.0f, 3.0f);
        // GAP (WP04 question): the meter's cells drawn unlit (the drawing's unlit cells, white at 6 %), its traces none
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 12; ++i)
                g.fillRoundedRectangle(o.x + mx + 20.0f * static_cast<float>(c), o.y + glassH - 14.0f - 7.0f * static_cast<float>(i), 15.0f, 5.0f, 1.0f);

        // printed: its shadow (black, 0.9 right and 1.5 down, at 75 %), then itself
        g.beginTransparencyLayer(0.75f);
        paintPrint(g, o.translated(0.9f, 1.5f), true);
        g.endTransparencyLayer();
        paintPrint(g, o, false);

        // the sheen: the drawing's diagonal gradient over the glass's own box (objectBoundingBox, so its lines run
        // parallel to the glass's other diagonal)
        {
            const float W = glass.getWidth(), H = glass.getHeight(), k = W * H / (W * W + H * H);
            juce::ColourGradient sheen(juce::Colours::white.withAlpha(0.0f), o.x, o.y, juce::Colours::white.withAlpha(0.0f), o.x + k * H, o.y + k * W, false);
            sheen.addColour(0.3, juce::Colours::white.withAlpha(0.0f));
            sheen.addColour(0.42, juce::Colours::white.withAlpha(0.075f));
            sheen.addColour(0.5, juce::Colours::white.withAlpha(0.02f));
            sheen.addColour(0.6, juce::Colours::white.withAlpha(0.05f));
            sheen.addColour(0.7, juce::Colours::white.withAlpha(0.0f));
            g.setGradientFill(sheen);
            g.fillRect(glass);
        }
        g.setColour(juce::Colours::white.withAlpha(0.1f));
        g.fillRect(o.x + 5.0f, o.y + 0.3f, glass.getWidth() - 10.0f, 1.0f);
    }

    void PlayStrip::paintPrint(juce::Graphics& g, juce::Point<float> o, bool shadow) const
    {
        const auto& p = skin().colours;
        const auto ink = shadow ? juce::Colours::black : p.glassInk;
        const auto amber = shadow ? juce::Colours::black : p.glassAmber;
        const std::array<juce::Colour, 4> tagColours { p.glassSource, p.glassFilter, p.glassEffect, p.glassAmp };
        // the layer letters, and "Out" over the meter
        letterOnBaseline(g, type::glassLetter(), ink, "A", o.x + 16.0f, o.y + ya + mid + 4.0f);
        letterOnBaseline(g, type::glassLetter(), ink, "B", o.x + 16.0f, o.y + yb + mid + 4.0f);
        letterOnBaseline(g, type::glassName(), ink, "OUT", o.x + mx, o.y + ya + 8.5f);

        juce::Path lines; // the scale under each block and its two ends, 0.8 wide at 55 %
        const auto block = [&](const Block& b, float x, float y)
        {
            const float tw = b.code.isNotEmpty() ? static_cast<float>(b.code.length()) * 6.0f + 7.0f : 0.0f;
            for (int k = 0; k <= 11; ++k)
            {
                lines.startNewSubPath(o.x + x + 12.0f * static_cast<float>(k), o.y + y + 16.0f + gh + 2.0f);
                lines.lineTo(o.x + x + 12.0f * static_cast<float>(k), o.y + y + 16.0f + gh + 2.0f + (k % 3 != 0 ? 2.5f : 5.0f));
            }
            lines.startNewSubPath(o.x + x, o.y + y + 16.0f);
            lines.lineTo(o.x + x, o.y + y + 16.0f + gh);
            lines.startNewSubPath(o.x + x + gw, o.y + y + 16.0f);
            lines.lineTo(o.x + x + gw, o.y + y + 16.0f + gh);
            if (b.code.isNotEmpty())
            {
                g.setColour(shadow ? juce::Colours::black : tagColours[static_cast<std::size_t>(b.colour)]);
                g.fillRoundedRectangle(o.x + x, o.y + y, tw, 11.0f, 2.0f);
                letterOnBaseline(g, type::glassTag(), shadow ? juce::Colours::black : p.glassTagInk, b.code, o.x + x + 3.5f, o.y + y + 8.5f);
            }
            letterOnBaseline(g, type::glassName(), ink, b.name.toUpperCase(), o.x + x + (tw > 0.0f ? tw + 6.0f : 0.0f), o.y + y + 8.5f);
        };
        // GAP (WP04 question): a layer of more than four blocks, or more than two master effects: the drawing has
        // room for four and two; the rest are not printed
        for (int layer = 0; layer < 2; ++layer)
        {
            const auto& row = picture.layers[static_cast<std::size_t>(layer)];
            for (std::size_t i = 0; i < row.size() && i < maxColumns; ++i)
                block(row[i], columnX[i], layer == 0 ? ya : yb);
        }
        for (std::size_t i = 0; i < picture.effects.size() && i < maxEffects; ++i)
            block(picture.effects[i], fx + 160.0f * static_cast<float>(i), fy);
        g.setColour(ink.withAlpha(0.55f));
        g.strokePath(lines, juce::PathStrokeType(0.8f));

        // the amber arrows: from block to block, both layers to the joint, the joint to the effects, on to "Out"
        juce::Path arrows;
        const auto arrow = [&](float x, float y)
        {
            arrows.startNewSubPath(o.x + x, o.y + y);
            arrows.lineTo(o.x + x + 18.0f, o.y + y);
            arrows.startNewSubPath(o.x + x + 13.0f, o.y + y - 4.0f);
            arrows.lineTo(o.x + x + 18.0f, o.y + y);
            arrows.lineTo(o.x + x + 13.0f, o.y + y + 4.0f);
        };
        std::array<int, 2> shown {};
        for (int layer = 0; layer < 2; ++layer)
        {
            const int n = static_cast<int>(std::min<std::size_t>(picture.layers[static_cast<std::size_t>(layer)].size(), maxColumns));
            shown[static_cast<std::size_t>(layer)] = n;
            for (int i = 0; i + 1 < n; ++i)
                arrow(columnX[static_cast<std::size_t>(i)] + gw + 6.0f, (layer == 0 ? ya : yb) + mid);
        }
        const float joint = (ya + yb) / 2.0f + mid;
        if (shown[0] > 0)
        {
            arrows.startNewSubPath(o.x + columnX[static_cast<std::size_t>(shown[0] - 1)] + gw + 7.0f, o.y + ya + mid);
            arrows.lineTo(o.x + jx, o.y + ya + mid);
            arrows.lineTo(o.x + jx, o.y + (shown[1] > 0 ? yb + mid : joint));
            if (shown[1] > 0)
                arrows.lineTo(o.x + columnX[static_cast<std::size_t>(shown[1] - 1)] + gw + 7.0f, o.y + yb + mid);
        }
        else if (shown[1] > 0)
        {
            arrows.startNewSubPath(o.x + columnX[static_cast<std::size_t>(shown[1] - 1)] + gw + 7.0f, o.y + yb + mid);
            arrows.lineTo(o.x + jx, o.y + yb + mid);
            arrows.lineTo(o.x + jx, o.y + joint);
        }
        arrow(jx, joint);
        for (std::size_t i = 0; i < picture.effects.size() && i < maxEffects; ++i)
            arrow(fx + 160.0f * static_cast<float>(i) + gw + 6.0f, fy + mid);
        g.setColour(amber);
        g.strokePath(arrows, juce::PathStrokeType(1.2f));

        // the meter's scale
        juce::Path scale;
        for (int i = 0; i < 12; i += 3)
        {
            scale.startNewSubPath(o.x + mx + 38.0f, o.y + glassH - 11.5f - 7.0f * static_cast<float>(i));
            scale.lineTo(o.x + mx + 42.0f, o.y + glassH - 11.5f - 7.0f * static_cast<float>(i));
        }
        g.setColour(ink.withAlpha(0.7f));
        g.strokePath(scale, juce::PathStrokeType(0.8f));
    }
}
