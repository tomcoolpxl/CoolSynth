// What the panel's drawing costs on the renderer the app uses: on Windows JUCE's Direct2D, here measured by painting
// into juce::NativeImageType images (Direct2D images on Windows), beside the software renderer the other panel tests
// time. A measuring group: it prints and never fails on a time. Group "Interface". The processor and the editor live on
// the heap (MSVC Debug frames). No window: Direct2D images need none, only the graphics device.

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <typeinfo>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/KeptImages.h"

namespace
{
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::controls::Knob;

    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    int presetIndexOf(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    struct Stats
    {
        std::vector<double> v;
        void add(double x) { v.push_back(x); }
        [[nodiscard]] double median() const
        {
            if (v.empty())
                return 0.0;
            auto s = v;
            std::sort(s.begin(), s.end());
            return s[s.size() / 2];
        }
        [[nodiscard]] double worst() const { return v.empty() ? 0.0 : *std::max_element(v.begin(), v.end()); }
        [[nodiscard]] juce::String says(int places = 2) const { return juce::String(median(), places) + " / " + juce::String(worst(), places); }
    };

    /** Every component under `c` (itself included) and the deepest level. */
    void countTree(const juce::Component& c, int depth, int& count, int& deepest, int& visible)
    {
        ++count;
        if (c.isVisible())
            ++visible;
        deepest = std::max(deepest, depth);
        for (auto* child : c.getChildren())
            countTree(*child, depth + 1, count, deepest, visible);
    }

    template <class T>
    T* findFirst(juce::Component& root, const std::function<bool(T&)>& wanted)
    {
        for (auto* child : root.getChildren())
        {
            if (! child->isVisible())
                continue;
            if (auto* t = dynamic_cast<T*>(child); t != nullptr && wanted(*t))
                return t;
            if (auto* deeper = findFirst<T>(*child, wanted))
                return deeper;
        }
        return nullptr;
    }

    juce::Component* findByType(juce::Component& root, const juce::String& part)
    {
        for (auto* child : root.getChildren())
        {
            if (! child->isVisible())
                continue;
            if (const juce::String n(typeid(*child).name()); n.contains("RackRow") && n.contains(part))
                return child;
            if (auto* deeper = findByType(*child, part))
                return deeper;
        }
        return nullptr;
    }

    void everySection(juce::Component& root, const std::function<void(coolsynth::panel::Section&)>& f)
    {
        for (auto* child : root.getChildren())
        {
            if (auto* s = dynamic_cast<coolsynth::panel::Section*>(child))
                f(*s);
            everySection(*child, f);
        }
    }

    juce::MouseEvent mouseAt(juce::Component& c, juce::Point<float> p, juce::Point<float> down, bool dragged)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), p,
                                juce::ModifierKeys().withFlags(dragged ? juce::ModifierKeys::leftButtonModifier : 0), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c,
                                now, down, now, 1, dragged);
    }

    /** A renderer to paint into: a target image of the board at `scale`, and for Direct2D a fence that waits until the
        graphics card has done what was asked (a 4 by 4 image with its main-memory backup on: ending a paint on it copies
        it back, which waits for every command sent before it). */
    struct Target
    {
        Target(bool native, bool gpu, float s, int w, int h)
            : scale(s), nativeType(native), d2d(native && gpu),
              image(juce::Image::ARGB, std::max(1, juce::roundToInt(static_cast<float>(w) * s)), std::max(1, juce::roundToInt(static_cast<float>(h) * s)), true,
                    native ? static_cast<const juce::ImageType&>(juce::NativeImageType()) : static_cast<const juce::ImageType&>(juce::SoftwareImageType())),
              fenceImage(juce::Image::ARGB, 4, 4, true, juce::NativeImageType())
        {
            if (d2d)
                image.setBackupEnabled(false); // a window's back buffer is never copied back
        }

        /** Waits for the graphics card, in ms; 0 for software. */
        double fence()
        {
            if (! d2d)
                return 0.0;
            const double t0 = nowMs();
            {
                juce::Graphics g(fenceImage);
                g.setColour(juce::Colours::red.withAlpha(static_cast<float>(++fenceCount % 7) / 7.0f + 0.1f));
                g.fillRect(0, 0, 1, 1);
            }
            return nowMs() - t0;
        }

        float scale;
        bool nativeType, d2d;
        juce::Image image, fenceImage;
        int fenceCount = 0;
    };

    struct PaintTime
    {
        double submitted = 0.0, done = 0.0;
    };

    /** Paints `area` of the board (the board's own units) as a window's peer clips it: the areas in whole pixels, then the
        scale (as PanelLiveTests' frame times). An empty area paints nothing. */
    PaintTime paintBoard(Target& t, juce::Component& board, const juce::RectangleList<int>& area)
    {
        if (area.isEmpty())
            return {};
        const double t0 = nowMs();
        {
            juce::Graphics g(t.image);
            juce::RectangleList<int> pixels;
            for (const auto& r : area)
                pixels.add((r.toFloat() * t.scale).getSmallestIntegerContainer());
            g.reduceClipRegion(pixels);
            g.addTransform(juce::AffineTransform::scale(t.scale));
            board.paintEntireComponent(g, false);
        }
        const double t1 = nowMs();
        const double f = t.fence();
        return { t1 - t0, t1 - t0 + f };
    }
}

class PanelD2DTimingTests final : public juce::UnitTest
{
public:
    PanelD2DTimingTests() : juce::UnitTest("Panel: Direct2D costs", "Interface") {}

    void runTest() override
    {
        beginTest("Direct2D and software side by side: the panel's cases, the shadow, the switch, a kept image, a frame's work");
        const juce::ScopedJuceInitialiser_GUI gui;
        {
            juce::Image probe(juce::Image::ARGB, 8, 8, true, juce::NativeImageType());
            nativeIsGpu = probe.setBackupEnabled(true);
        }
        const bool windows = (juce::SystemStats::getOperatingSystemType() & juce::SystemStats::Windows) != 0;
        if (windows && ! nativeIsGpu)
        {
            logMessage("no Direct2D image could be made here (no graphics device): nothing measured");
            return;
        }
        nativeName = nativeIsGpu ? (windows ? "Direct2D" : "native (GPU)") : "native";
        logMessage("renderers: " + nativeName + " (juce::NativeImageType) against software (juce::SoftwareImageType); "
#if JUCE_DEBUG
                   "build: Debug (JUCE_DEBUG on)"
#else
                   "build: Release"
#endif
        );
        logMessage("each line: median / worst of " + juce::String(runs) + " runs in ms; 'work' is the step and the frame's catch-up, 'paint' the drawing it asked "
                   "for, 'gpu' the paint until the graphics card is done (Direct2D only)");

        synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndexOf("Supersaw"));
        editor.reset(synth->createEditorAndMakeActive());
        panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr, "the panel opens");
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        board.setShowingForTesting(true);
        synth->prepareToPlay(48000.0, 256);

        // the first paint of all, before any kept image or shaped word exists (each renderer its own editor)
        firstPaints();

        if (! synth->getViewState().lidOpen)
            (void) panel->clickForMcp("lid");
        panel->frameNow();
        {
            int count = 0, deepest = 0, visible = 0;
            countTree(*panel, 0, count, deepest, visible);
            logMessage("components: " + juce::String(count) + " under the editor (" + juce::String(visible) + " visible), the deepest " + juce::String(deepest)
                       + " levels; lid open on layer A, Supersaw");
        }

        apart();

        for (const float scale : { 1.0f, 1.75f, 0.8f })
            for (const bool native : { true, false })
                cases(scale, native);

        board.setShowingForTesting(false);
        synth->releaseResources();
        editor.reset();
        synth.reset();
    }

private:
    static constexpr int runs = 31;
    bool nativeIsGpu = false;
    juce::String nativeName;
    std::unique_ptr<SynthAudioProcessor> synth;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    PanelEditor* panel = nullptr;
    double clock = 100.0;

    juce::String rendererName(bool native) const { return native ? nativeName : juce::String("software"); }

    void firstPaints()
    {
        for (const bool native : { true, false })
        {
            auto s = std::make_unique<SynthAudioProcessor>();
            s->setCurrentProgram(presetIndexOf("Supersaw"));
            std::unique_ptr<juce::AudioProcessorEditor> e(s->createEditorAndMakeActive());
            auto* p = dynamic_cast<PanelEditor*>(e.get());
            if (p == nullptr)
                continue;
            auto& b = p->board();
            Target t(native, nativeIsGpu, 1.75f, b.getWidth(), b.getHeight());
            const int made0 = coolsynth::kit::KeptImages::madeForTesting;
            const auto first = paintBoard(t, b, b.getLocalBounds());
            const int made = coolsynth::kit::KeptImages::madeForTesting - made0;
            const auto second = paintBoard(t, b, b.getLocalBounds());
            logMessage("[1.75, " + rendererName(native) + "] the very first paint of a new editor (lid closed, " + juce::String(b.getWidth()) + " x "
                       + juce::String(b.getHeight()) + "): " + juce::String(first.submitted, 1) + " ms (gpu " + juce::String(first.done, 1) + "), "
                       + juce::String(made) + " kept images made; the next paint " + juce::String(second.submitted, 2) + " (gpu " + juce::String(second.done, 2) + ")");
        }
    }

    /** The repaints asked since `forget`, as one list in the board's units; their count and summed area. */
    juce::RectangleList<int> asked(int& count, double& area)
    {
        auto& board = panel->board();
        auto& r = board.repaints();
        juce::RectangleList<int> dirty;
        count = static_cast<int>(r.since().size());
        area = 0.0;
        for (std::size_t k = 0; k < r.since().size(); ++k)
            if (auto* c = r.since()[k]; c != nullptr)
            {
                const auto a = board.getLocalArea(c, r.areasSince()[k]);
                area += static_cast<double>(a.getWidth()) * static_cast<double>(a.getHeight());
                dirty.add(a);
            }
        return dirty;
    }

    /** A case: `step` changes something (its time is the work, with the frame's catch-up after it), then what it asked
        for is painted; `whole` paints the whole board (a layout change: a fold, a tab, the lid). */
    void measure(Target& t, const juce::String& what, const std::function<void(int run)>& step, bool whole = false, int warm = 2,
                 const std::function<void(int run)>& untimed = {}, bool catchUpAfter = true)
    {
        auto& board = panel->board();
        Stats work, paint, gpu;
        double askedSum = 0.0, areaSum = 0.0, rectsSum = 0.0, madeSum = 0.0;
        for (int i = 0; i < runs + warm; ++i)
        {
            if (untimed)
                untimed(i);
            board.repaints().forget();
            const int made0 = coolsynth::kit::KeptImages::madeForTesting;
            const double t0 = nowMs();
            step(i);
            if (catchUpAfter)
                panel->frameNow();
            const double t1 = nowMs();
            int count = 0;
            double area = 0.0;
            auto dirty = asked(count, area);
            if (whole)
                dirty = juce::RectangleList<int>(board.getLocalBounds());
            const auto p = paintBoard(t, board, dirty);
            if (i < warm)
                continue;
            work.add(t1 - t0);
            paint.add(p.submitted);
            gpu.add(p.done);
            askedSum += count;
            areaSum += area;
            rectsSum += dirty.getNumRectangles();
            madeSum += coolsynth::kit::KeptImages::madeForTesting - made0;
        }
        const double n = runs;
        logMessage("[" + juce::String(t.scale, 2) + ", " + rendererName(t.nativeType) + "] " + what
                   + ": work " + work.says() + "; paint " + paint.says() + (t.d2d ? "; gpu " + gpu.says() : juce::String())
                   + "; asked " + juce::String(askedSum / n, 1) + " repaints, " + juce::String(areaSum / n, 0) + " sq units (" + juce::String(rectsSum / n, 1)
                   + " rects painted" + (whole ? ", the whole board" : "") + "); kept images made " + juce::String(madeSum / n, 2) + " a run");
    }

    void playBlocks(bool noteOn)
    {
        juce::AudioBuffer<float> buffer(2, 256);
        for (int b = 0; b < 3; ++b)
        {
            juce::MidiBuffer midi;
            if (noteOn && b == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
            buffer.clear();
            synth->processBlock(buffer, midi);
        }
    }

    int pinsShown() const
    {
        int n = 0;
        for (int k = 1; k <= 8; ++k)
            n += synth->getInterfaceModel().pinTargetOf(k) != nullptr ? 1 : 0;
        return n;
    }

    void setPins(bool four)
    {
        for (int k = 0; k < 8; ++k)
            if (! synth->pinOf(k).empty())
                synth->unpinKnob(k);
        if (four)
        {
            const juce::StringArray ids { "pA.g1.p1", "pA.p1.p1", "pA.p1.p2", "pA.env2.attack" };
            for (int k = 0; k < 4; ++k)
                if (synth->canPin(ids[k]))
                    synth->pinToKnob(ids[k], k);
        }
        panel->frameNow();
    }

    Knob* cardKnob()
    {
        // a card's knob that is never idle: Env 1's Attack where it shows, else the first card knob
        const auto usable = [](Knob& k) { return k.parameter() != nullptr && ! k.pill && ! k.fader && k.getWidth() > 30; };
        if (auto* k = findFirst<Knob>(panel->board(), [usable](Knob& k) { return usable(k) && k.parameter()->getParameterID().endsWith("env1.attack"); }))
            return k;
        return findFirst<Knob>(panel->board().rack().row(0), usable);
    }

    void cases(float scale, bool native)
    {
        auto& board = panel->board();
        auto& model = synth->getInterfaceModel();
        (void) model;
        Target t(native, nativeIsGpu, scale, board.getWidth(), board.getHeight() + 400);
        // the kept images at this scale, made once
        (void) paintBoard(t, board, board.getLocalBounds());

        // a full paint, warm (kept images there) and cold (every section's kept image dropped first)
        measure(t, "full paint, warm", [](int) {}, true);
        measure(t, "full paint, cold (every kept image made again)", [this](int) { everySection(panel->board(), [](coolsynth::panel::Section& s) { s.remake(); }); }, true);

        // Supersaw playing, the scope and the meter moving, with 0 and with 4 pins
        for (const bool four : { false, true })
        {
            setPins(four);
            bool first = true;
            measure(t, "a frame, Supersaw playing (scope and meter), " + juce::String(pinsShown()) + " of 8 knobs with a pin target" + (four ? " (4 pinned)" : " (none pinned)"),
                    [this](int)
                    {
                        clock += 1.0 / 60.0;
                        panel->board().frame(clock); // the frame clock's whole tick: the catch-up and the live pass
                    },
                    false, 10,
                    [this, &first](int)
                    {
                        playBlocks(first); // about 1/60 s of sound, not timed
                        first = false;
                    },
                    false);
            synth->releaseResources();
            synth->prepareToPlay(48000.0, 256);
        }
        setPins(false);

        // one knob-drag step on a card's knob
        if (auto* k = cardKnob())
        {
            const auto down = k->centre();
            k->mouseDown(mouseAt(*k, down, down, false));
            measure(t, "one knob-drag step (" + (k->parameter() != nullptr ? k->parameter()->getName(30) : juce::String()) + ")",
                    [k, down, &board](int run)
                    {
                        const float y = down.y - 2.0f * static_cast<float>(run % 20 < 10 ? run % 10 : 10 - run % 10);
                        const auto e = mouseAt(*k, { down.x, y }, down, true);
                        k->mouseDrag(e);
                        static_cast<juce::Component&>(board).mouseDrag(e);
                    });
            k->mouseUp(mouseAt(*k, down, down, true));
            while (synth->undo())
                ;
            panel->frameNow();
        }
        else
            logMessage("  no card knob found for the drag");

        // hovering on and off a lane label (the label lights with its tag shadow drawn live)
        if (auto* label = findByType(board, "Label"))
            measure(t, "hover on and off a lane label", [&board, label](int run) { board.pointAtForTesting(run % 2 == 0 ? label : nullptr); });
        else
            logMessage("  no lane label found");
        board.pointAtForTesting(nullptr);

        // an On/Off switch clicked (its value toggled as a click toggles it)
        if (auto* sw = findFirst<Knob>(board, [](Knob& k) { return k.pill && k.parameter() != nullptr; }))
            measure(t, "an On/Off switch clicked (" + sw->parameter()->getName(30) + ")",
                    [sw](int)
                    {
                        auto* p = sw->parameter();
                        p->beginChangeGesture();
                        p->setValueNotifyingHost(p->getValue() < 0.5f ? 1.0f : 0.0f);
                        p->endChangeGesture();
                    });
        else
            logMessage("  no On/Off switch in view on layer A");

        // fold and unfold a card
        measure(t, "fold and unfold a card (A G1, in turn)",
                [this](int run) { (void) panel->clickForMcp(run % 2 == 0 ? "card.A.G1.fold" : "card.A.G1.grow"); }, true);
        if (board.map().find("card.A.G1.fold") == nullptr)
            (void) panel->clickForMcp("card.A.G1.grow");

        // Layer A to B to Matrix
        measure(t, "tab switch, Layer A to B to Matrix (in turn)",
                [this](int run)
                {
                    static const char* tabs[] = { "tab.layerB", "tab.matrix", "tab.layerA" };
                    (void) panel->clickForMcp(tabs[run % 3]);
                },
                true);
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();

        // a Matrix list scroll step (with enough routings to scroll)
        {
            auto& routings = synth->getModRoutings();
            const int sources[] = { static_cast<int>(sv3::ModSource::lfo1), static_cast<int>(sv3::ModSource::lfo2), static_cast<int>(sv3::ModSource::glfo1),
                                    static_cast<int>(sv3::ModSource::velocity) };
            const juce::StringArray targets { "pA.g1.p1", "pA.p1.p1", "pA.p1.p2", "pA.p2.p1" };
            for (int s = 0; s < 4; ++s)
                for (int d = 0; d < 4; ++d)
                    (void) routings.add(0, sources[s], targets[d], 0.2f);
            (void) panel->clickForMcp("tab.matrix");
            (void) panel->clickForMcp("matrix.list"); // the list, not the grid
            panel->frameNow();
            auto& m = board.matrix();
            measure(t, "a Matrix list scroll step, a notch down then up (16 routings added)",
                    [&m](int run)
                    {
                        const auto now = juce::Time::getCurrentTime();
                        m.mouseWheelMove(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), m.getLocalBounds().getCentre().toFloat(), {}, 1.0f, 0.0f, 0.0f,
                                                          0.0f, 0.0f, &m, &m, now, {}, now, 1, false),
                                         juce::MouseWheelDetails { 0.0f, run % 2 == 0 ? -1.0f : 1.0f, false, false, false });
                    });
            (void) panel->clickForMcp("tab.layerA");
            while (synth->undo())
                ;
            panel->frameNow();
        }

        // the lid closed and opened, in turn
        measure(t, "the lid closed and opened (in turn)", [this](int) { (void) panel->clickForMcp("lid"); }, true);
        if (! synth->getViewState().lidOpen)
            (void) panel->clickForMcp("lid");
        panel->frameNow();
    }

    /** The parts timed apart: the lane label's shadow, a switch's paint, a kept image made with and without its backup,
        a frame's catch-up. */
    void apart()
    {
        auto& board = panel->board();
        const float scale = 1.75f;

        // one DropShadow::drawForPath of the lane label's shadow (radius 6), into a 120 by 240 target
        for (const bool native : { true, false })
        {
            Target t(native, nativeIsGpu, scale, 120, 240);
            juce::Path tag;
            tag.addRoundedRectangle(20.0f, 20.0f, 22.0f, 180.0f, 8.0f, 8.0f, true, false, true, false);
            Stats ms, done;
            for (int i = 0; i < runs + 2; ++i)
            {
                const double t0 = nowMs();
                {
                    juce::Graphics g(t.image);
                    g.addTransform(juce::AffineTransform::scale(scale));
                    juce::DropShadow(juce::Colours::black.withAlpha(0.3f), 6, {}).drawForPath(g, tag);
                }
                const double t1 = nowMs();
                const double f = t.fence();
                if (i >= 2)
                {
                    ms.add(t1 - t0);
                    done.add(t1 - t0 + f);
                }
            }
            logMessage("[1.75, " + rendererName(native) + "] one DropShadow::drawForPath, radius 6, the lane label's tag (22 by 180): " + ms.says(3)
                       + (native && nativeIsGpu ? "; gpu " + done.says(3) : juce::String()));
        }
        if (nativeIsGpu)
        {
            Target t(true, true, scale, 120, 240);
            Stats f;
            for (int i = 0; i < runs; ++i)
                f.add(t.fence());
            logMessage("  the fence alone (a 4 by 4 image copied back): " + f.says(3) + " (in every 'gpu' figure)");
        }

        // one On/Off switch's own paint
        if (auto* sw = findFirst<Knob>(board, [](Knob& k) { return k.pill && k.parameter() != nullptr; }))
        {
            for (const bool native : { true, false })
            {
                Target t(native, nativeIsGpu, scale, sw->getWidth(), sw->getHeight());
                Stats ms, done;
                for (int i = 0; i < runs + 2; ++i)
                {
                    const double t0 = nowMs();
                    {
                        juce::Graphics g(t.image);
                        g.addTransform(juce::AffineTransform::scale(scale));
                        sw->paintEntireComponent(g, false);
                    }
                    const double t1 = nowMs();
                    const double f = t.fence();
                    if (i >= 2)
                    {
                        ms.add(t1 - t0);
                        done.add(t1 - t0 + f);
                    }
                }
                logMessage("[1.75, " + rendererName(native) + "] one On/Off switch's own paint (" + sw->parameter()->getName(30) + ", " + juce::String(sw->getWidth())
                           + " x " + juce::String(sw->getHeight()) + "): " + ms.says(3) + (native && nativeIsGpu ? "; gpu " + done.says(3) : juce::String()));
            }
        }
        else
            logMessage("  no On/Off switch in view for the switch's own paint");

        // one kept image made again: the largest rack row's still picture, with and without the main-memory backup
        coolsynth::panel::Section* row = nullptr;
        everySection(board,
                     [&row](coolsynth::panel::Section& s)
                     {
                         if (dynamic_cast<coolsynth::panel::RackRow*>(&s) != nullptr && s.isVisible()
                             && (row == nullptr || s.getWidth() * s.getHeight() > row->getWidth() * row->getHeight()))
                             row = &s;
                     });
        if (row == nullptr)
            row = &board.playStrip();
        const auto w = juce::roundToInt(static_cast<float>(row->getWidth()) * scale), h = juce::roundToInt(static_cast<float>(row->getHeight()) * scale);
        for (int kind = 0; kind < 3; ++kind)
        {
            if (kind < 2 && ! nativeIsGpu)
                continue;
            Stats ms, done;
            juce::Image fence(juce::Image::ARGB, 4, 4, true, juce::NativeImageType());
            for (int i = 0; i < runs + 2; ++i)
            {
                const double t0 = nowMs();
                juce::Image image(juce::Image::RGB, w, h, true, kind < 2 ? static_cast<const juce::ImageType&>(juce::NativeImageType())
                                                                         : static_cast<const juce::ImageType&>(juce::SoftwareImageType()));
                if (kind == 1)
                    image.setBackupEnabled(false);
                {
                    juce::Graphics g(image);
                    g.addTransform(juce::AffineTransform::scale(scale));
                    row->paintStill(g);
                }
                const double t1 = nowMs();
                double f = 0.0;
                if (kind == 1)
                {
                    const double f0 = nowMs();
                    {
                        juce::Graphics g(fence);
                        g.setColour(juce::Colours::red.withAlpha(static_cast<float>(i % 7) / 7.0f + 0.1f));
                        g.fillRect(0, 0, 1, 1);
                    }
                    f = nowMs() - f0;
                }
                if (i >= 2)
                {
                    ms.add(t1 - t0);
                    done.add(t1 - t0 + f);
                }
            }
            const juce::String which = kind == 0 ? nativeName + ", backup on (as the panel makes them)" : kind == 1 ? nativeName + ", backup off" : juce::String("software");
            logMessage("[1.75] one kept image made again, the largest rack row's still picture (" + juce::String(w) + " x " + juce::String(h) + " pixels), " + which + ": "
                       + ms.says() + (kind == 1 ? "; gpu " + done.says() : juce::String()));
        }

        // one frame's catch-up (Board::catchUp): 0 and 4 pins, the pointer over the board, during a drag
        const auto tick = [&](const juce::String& what, const std::function<void(int)>& before)
        {
            Stats ms;
            for (int i = 0; i < runs + 5; ++i)
            {
                if (before)
                    before(i);
                const double t0 = nowMs();
                board.catchUp();
                if (i >= 5)
                    ms.add((nowMs() - t0) * 1000.0);
            }
            logMessage("one Board::catchUp, " + what + " (us): " + ms.says(1));
        };
        setPins(false);
        tick("quiet, " + juce::String(pinsShown()) + " knobs with a pin target, none pinned, the pointer away", {});
        setPins(true);
        tick("quiet, 4 pinned (" + juce::String(pinsShown()) + " with a target), the pointer away", {});
        if (auto* k = cardKnob())
        {
            board.pointAtForTesting(k);
            tick("4 pinned, the pointer resting on a card's knob", {});
            board.pointAtForTesting(nullptr);
            const auto down = k->centre();
            k->mouseDown(mouseAt(*k, down, down, false));
            tick("4 pinned, during a knob drag (each tick after one drag step)",
                 [k, down, &board](int run)
                 {
                     const auto e = mouseAt(*k, { down.x, down.y - 2.0f * static_cast<float>(run % 10) }, down, true);
                     k->mouseDrag(e);
                     static_cast<juce::Component&>(board).mouseDrag(e);
                 });
            k->mouseUp(mouseAt(*k, down, down, true));
            while (synth->undo())
                ;
        }
        setPins(false);
        panel->frameNow();
    }
};

static PanelD2DTimingTests panelD2DTimingTests;
