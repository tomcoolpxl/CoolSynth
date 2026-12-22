// What the panel's drawing costs on the renderer the app uses: on Windows JUCE's Direct2D, here measured by painting
// into juce::NativeImageType images (Direct2D images on Windows), beside the software renderer the other panel tests
// time. A measuring group: it prints and never fails on a time. Group "Interface". The processor and the editor live on
// the heap (MSVC Debug frames). No window: Direct2D images need none, only the graphics device.

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <typeinfo>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/KeptImages.h"
#include "ui/kit/Draw.h"
#include "GraphicsDeviceLoss.h"
#include <tuple>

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
        breakdowns();

        for (const float scale : { 1.0f, 1.75f, 0.8f })
            for (const bool native : { true, false })
                cases(scale, native);

        board.setShowingForTesting(false);
        synth->releaseResources();
        scratch.reset();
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
        // 0.18.4: the board's wait after a change of size (120 ms, then every picture made at the new scale) ended first:
        // with no message loop here it never ended, so the sections kept the pictures of the first scale painted (1.75)
        // and the 1.0 and 0.8 lines drew those, resampled
        // (the paint at a new scale is what starts the wait: painted once, waited out, painted again)
        (void) paintBoard(t, board, board.getLocalBounds());
        for (int tries = 0; tries < 3 && (board.resizing() || std::abs(board.playStrip().scaleKept() - scale) > 0.001f); ++tries)
        {
            juce::Thread::sleep(130);
            juce::Timer::callPendingTimersSynchronously();
            (void) paintBoard(t, board, board.getLocalBounds());
        }
        // the kept images at this scale, made once
        (void) paintBoard(t, board, board.getLocalBounds());
        {
            const float kept = board.playStrip().scaleKept();
            logMessage("[" + juce::String(scale, 2) + ", " + rendererName(native) + "] the pictures kept at " + juce::String(kept, 3)
                       + (board.resizing() ? " (the board still waits after a change of size)" : ""));
            expect(std::abs(kept - scale) < 0.001f, "the pictures made at this scale: kept at " + juce::String(kept, 3) + " for " + juce::String(scale, 2));
        }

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
        // Layer A to B and back: each tab seen just before
        measure(t, "tab switch, Layer A to B and back (each seen before)", [this](int run) { (void) panel->clickForMcp(run % 2 == 0 ? "tab.layerB" : "tab.layerA"); }, true);
        {
            std::int64_t pixels = 0;
            everySection(board, [&pixels](coolsynth::panel::Section& s) { pixels += s.keptPixels(); });
            const auto mb = [](std::int64_t px) { return juce::String(static_cast<double>(px) * 4.0 / (1024.0 * 1024.0), 1) + " MB"; };
            logMessage("[" + juce::String(t.scale, 2) + ", " + rendererName(t.nativeType) + "] kept pictures after the tab cases: every section's " + mb(pixels)
                       + "; the editor's ground " + juce::String(board.editor().keptCount()) + " pictures, " + mb(board.editor().keptPixels()));
        }
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();

        // one drag step on EG int, which the first filter's Env follows (one setting, two knobs)
        if (auto* k = dynamic_cast<Knob*>(board.map().find("card.A.EG.knob.3")))
        {
            const auto down = k->centre();
            k->mouseDown(mouseAt(*k, down, down, false));
            measure(t, "one drag step on EG int (the filter's Env follows)",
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
            logMessage("  no EG int knob found");

        // a Matrix list scroll step (with enough routings to scroll)
        {
            addRoutings();
            (void) panel->clickForMcp("tab.matrix");
            (void) panel->clickForMcp("matrix.list"); // the list, not the grid
            panel->frameNow();
            auto& m = board.matrix();
            measure(t, "a Matrix list scroll step, a notch down then up (16 routings added)", [&m](int run) { wheel(m, run % 2 == 0 ? -1.0f : 1.0f); });
            measure(t, "a Matrix list scroll step, two notches down then two up", [&m](int run) { wheel(m, run % 4 < 2 ? -1.0f : 1.0f); });
            (void) panel->clickForMcp("tab.layerA");
            while (synth->undo())
                ;
            panel->frameNow();
        }

        // the Editor view hidden and shown, in turn (0.25.0, D604: "lid" names view.editor)
        measure(t, "the Editor view hidden and shown (in turn)", [this](int) { (void) panel->clickForMcp("view.editor"); }, true);
        if (! synth->getViewState().lidOpen)
            (void) panel->clickForMcp("lid");
        panel->frameNow();
    }

    static juce::String partName(const juce::Component& c)
    {
        juce::String n(typeid(c).name());
        n = n.fromLastOccurrenceOf("::", false, false).replace("class ", "").replace("struct ", "");
        return n + "@" + juce::String(c.getY());
    }

    static bool shownIn(const juce::Component& root, const juce::Component& c)
    {
        for (auto* p = &c; p != nullptr && p != &root; p = p->getParentComponent())
            if (! p->isVisible())
                return false;
        return true;
    }

    std::vector<coolsynth::panel::Section*> shownSections()
    {
        std::vector<coolsynth::panel::Section*> all;
        auto& board = panel->board();
        everySection(board, [&](coolsynth::panel::Section& s) { if (shownIn(board, s)) all.push_back(&s); });
        return all;
    }

    /** Where a step's time goes (Direct2D, 1.75): the step itself; each section's lookAgain and readValues timed apart
        before the frame's catch-up (which then finds them done); the rest of the catch-up; who asked for repaints; each
        section painted alone afterwards, with the kept images it made. `before` sets the start, untimed. */
    void breakdown(const juce::String& what, const std::function<void(int)>& before, const std::function<void(int)>& step, int n = 7)
    {
        auto& board = panel->board();
        Target t(true, nativeIsGpu, 1.75f, board.getWidth(), board.getHeight() + 400);
        struct Sum
        {
            double ms = 0.0, made = 0.0;
        };
        std::map<juce::String, Sum> looks, reads, paints;
        std::map<juce::String, double> askers;
        Stats stepMs, restMs, lookMs, readMs, paintMs;
        for (int i = 0; i < n + 1; ++i)
        {
            if (before)
                before(i);
            panel->frameNow();
            (void) paintBoard(t, board, board.getLocalBounds());
            board.repaints().forget();
            const double t0 = nowMs();
            step(i);
            const double t1 = nowMs();
            double l = 0.0, r = 0.0;
            for (auto* s : shownSections())
            {
                const double a = nowMs();
                s->lookAgain();
                const double b = nowMs();
                if (i > 0)
                    looks[partName(*s)].ms += b - a;
                l += b - a;
            }
            for (auto* s : shownSections())
            {
                const double a = nowMs();
                s->readValues();
                const double b = nowMs();
                if (i > 0)
                    reads[partName(*s)].ms += b - a;
                r += b - a;
            }
            const double t2 = nowMs();
            panel->frameNow();
            const double t3 = nowMs();
            if (i > 0)
                for (auto* c : board.repaints().since())
                    if (c != nullptr)
                        askers[partName(*c)] += 1.0;
            double p = 0.0;
            for (auto* s : shownSections())
            {
                const int made0 = coolsynth::kit::KeptImages::madeForTesting;
                const double a = nowMs();
                {
                    juce::Graphics g(t.image);
                    g.addTransform(juce::AffineTransform::scale(t.scale));
                    g.addTransform(juce::AffineTransform::translation(board.getLocalPoint(s, juce::Point<int>()).toFloat()));
                    s->paintEntireComponent(g, false);
                }
                const double b = nowMs() + t.fence();
                if (i > 0)
                {
                    paints[partName(*s)].ms += b - a;
                    paints[partName(*s)].made += coolsynth::kit::KeptImages::madeForTesting - made0;
                }
                p += b - a;
            }
            if (i > 0)
            {
                stepMs.add(t1 - t0);
                lookMs.add(l);
                readMs.add(r);
                restMs.add(t3 - t2);
                paintMs.add(p);
            }
        }
        const auto top = [n](const std::map<juce::String, Sum>& m, bool made)
        {
            std::vector<std::pair<juce::String, Sum>> v(m.begin(), m.end());
            std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second.ms > b.second.ms; });
            juce::StringArray out;
            for (std::size_t k = 0; k < v.size() && k < 7; ++k)
                out.add(v[k].first + " " + juce::String(v[k].second.ms / n, 2) + (made ? " (" + juce::String(v[k].second.made / n, 1) + " made)" : juce::String()));
            return out.joinIntoString(", ");
        };
        std::vector<std::pair<juce::String, double>> a(askers.begin(), askers.end());
        std::sort(a.begin(), a.end(), [](const auto& x, const auto& y) { return x.second > y.second; });
        juce::StringArray asked;
        for (std::size_t k = 0; k < a.size() && k < 8; ++k)
            asked.add(a[k].first + " x" + juce::String(a[k].second / n, 1));
        logMessage("[breakdown, 1.75 " + nativeName + "] " + what + ": step " + stepMs.says() + "; lookAgain " + lookMs.says() + "; readValues " + readMs.says()
                   + "; rest of the catch-up " + restMs.says() + "; sections painted alone (gpu) " + paintMs.says());
        logMessage("  lookAgain: " + top(looks, false));
        logMessage("  readValues: " + top(reads, false));
        logMessage("  painted: " + top(paints, true));
        logMessage("  repaints asked by: " + asked.joinIntoString(", "));
    }

    void breakdowns()
    {
        auto& board = panel->board();
        auto& view = synth->getViewState();
        // the pieces of a layout change, timed alone
        {
            Stats remember, changed, rackLayOut;
            for (int i = 0; i < runs; ++i)
            {
                double a = nowMs();
                synth->rememberViewState();
                remember.add(nowMs() - a);
                a = nowMs();
                board.viewChanged();
                changed.add(nowMs() - a);
                a = nowMs();
                // 0.25.0 (D604): the editor's lanes start under the bar and the views shown above them: the board's own top
                board.rack().layOut(board.rack().editorTop(), view.lidOpen && view.tab < 2);
                rackLayOut.add(nowMs() - a);
            }
            logMessage("[pieces] rememberViewState " + remember.says() + "; Board::viewChanged (layOut, nothing changed) " + changed.says()
                       + "; Rack::layOut alone " + rackLayOut.says());
        }
        const auto click = [this](const char* part) { (void) panel->clickForMcp(part); };
        breakdown("tab Layer A to B", [&](int) { click("tab.layerA"); }, [&](int) { click("tab.layerB"); });
        breakdown("tab Layer B back to A (both painted before)",
                  [&](int)
                  {
                      click("tab.layerA");
                      panel->frameNow();
                      (void) paintBoard(*scratchTarget(), board, board.getLocalBounds());
                      click("tab.layerB");
                  },
                  [&](int) { click("tab.layerA"); });
        breakdown("tab Layer A to Matrix", [&](int) { click("tab.layerA"); }, [&](int) { click("tab.matrix"); });
        click("tab.layerA");
        breakdown("fold A G1", [&](int) { if (board.map().find("card.A.G1.fold") == nullptr) click("card.A.G1.grow"); }, [&](int) { click("card.A.G1.fold"); });
        breakdown("unfold A G1", [&](int) { if (board.map().find("card.A.G1.fold") != nullptr) click("card.A.G1.fold"); }, [&](int) { click("card.A.G1.grow"); });
        if (board.map().find("card.A.G1.fold") == nullptr)
            click("card.A.G1.grow");
        panel->frameNow();
        for (const char* part : { "card.A.EG.knob.3", "card.A.EG.knob.1" })
            if (auto* k = dynamic_cast<Knob*>(board.map().find(part)))
            {
                const auto down = k->centre();
                k->mouseDown(mouseAt(*k, down, down, false));
                breakdown(juce::String("one drag step on ") + part + " (" + k->name + ")", {},
                          [k, down, &board](int run)
                          {
                              const auto e = mouseAt(*k, { down.x, down.y - 2.0f * static_cast<float>(run % 10 + 1) }, down, true);
                              k->mouseDrag(e);
                              static_cast<juce::Component&>(board).mouseDrag(e);
                          });
                k->mouseUp(mouseAt(*k, down, down, true));
                while (synth->undo())
                    ;
                panel->frameNow();
            }
        {
            addRoutings();
            click("tab.matrix");
            click("matrix.list");
            panel->frameNow();
            auto& m = board.matrix();
            breakdown("a Matrix list notch down", [&](int) { wheel(m, 4.0f); wheel(m, 4.0f); }, [&](int) { wheel(m, -1.0f); });
            click("tab.layerA");
            while (synth->undo())
                ;
            panel->frameNow();
        }
    }

    Target* scratchTarget()
    {
        auto& board = panel->board();
        if (scratch == nullptr)
            scratch = std::make_unique<Target>(true, nativeIsGpu, 1.75f, board.getWidth(), board.getHeight() + 400);
        return scratch.get();
    }
    std::unique_ptr<Target> scratch;

    void addRoutings()
    {
        auto& routings = synth->getModRoutings();
        const int sources[] = { static_cast<int>(sv3::ModSource::lfo1), static_cast<int>(sv3::ModSource::lfo2), static_cast<int>(sv3::ModSource::glfo1),
                                static_cast<int>(sv3::ModSource::velocity) };
        const juce::StringArray targets { "pA.g1.p1", "pA.p1.p1", "pA.p1.p2", "pA.p2.p1" };
        for (int s = 0; s < 4; ++s)
            for (int d = 0; d < 4; ++d)
                (void) routings.add(0, sources[s], targets[d], 0.2f);
    }

    static void wheel(juce::Component& m, float deltaY)
    {
        const auto now = juce::Time::getCurrentTime();
        m.mouseWheelMove(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), m.getLocalBounds().getCentre().toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          &m, &m, now, {}, now, 1, false),
                         juce::MouseWheelDetails { 0.0f, deltaY, false, false, false });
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

// 0.18.2 (D577): the faster panel's checks. Its own group, apart from the timing group, which never fails.
class FasterPanelTests final : public juce::UnitTest
{
public:
    FasterPanelTests() : juce::UnitTest("0.18.2: the faster panel, the same pixels", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The panel opens"); // before the first expect: the group may run alone (D580)
        synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(1);
        editor.reset(synth->createEditorAndMakeActive());
        panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr, "the panel opens");
        if (panel == nullptr)
            return;
        panel->board().setShowingForTesting(true);
        if (! synth->getViewState().lidOpen)
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();

        lostDevice();
        tabSeenBefore();
        scrollNotch();
        dragTick();
        deviceLost(); // on its own panel (D580)

        panel->board().setShowingForTesting(false);
        editor.reset();
        synth.reset();
    }

private:
    std::unique_ptr<SynthAudioProcessor> synth;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    PanelEditor* panel = nullptr;

    /** The whole board painted at 1.75 into a software image (the kept images are the renderer's own kind). */
    juce::Image picture()
    {
        auto& board = panel->board();
        juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(board.getWidth()) * 1.75f), juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f),
                          true, juce::SoftwareImageType());
        {
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            board.paintEntireComponent(g, false);
        }
        return image;
    }

    /** A board painted at 1.75 into the window's own kind of image (Direct2D on Windows): its kept pictures and stored
        shadows drawn on the graphics card. */
    static juce::Image cardPicture(coolsynth::panel::Board& board)
    {
        juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(board.getWidth()) * 1.75f), juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f),
                          true, juce::NativeImageType());
        {
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            board.paintEntireComponent(g, false);
        }
        return image;
    }

    /** A panel built afresh as runTest builds it (preset 1, the lid open, Layer A), for the pixels to compare with.
        0.32.0 (D647): a click on "+ Layer B" adds an Init layer B, so a panel that clicked tab.layerB on a sound with
        no layer B has one: `withLayerB` adds it to the fresh panel the same way ("layer.add"), one undo step each. */
    struct Fresh
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };
    static std::unique_ptr<Fresh> fresh(const char* tab, bool withLayerB = false)
    {
        auto f = std::make_unique<Fresh>();
        f->synth = std::make_unique<SynthAudioProcessor>();
        f->synth->setCurrentProgram(1);
        f->editor.reset(f->synth->createEditorAndMakeActive());
        f->panel = dynamic_cast<PanelEditor*>(f->editor.get());
        if (f->panel != nullptr)
        {
            f->panel->board().setShowingForTesting(true);
            if (! f->synth->getViewState().lidOpen)
                (void) f->panel->clickForMcp("lid");
            if (withLayerB && f->synth->getInterfaceModel().layerEmpty(1))
            {
                (void) f->panel->clickForMcp("layer.add");
                f->panel->frameNow();
                (void) f->panel->clickForMcp("tab.layerA"); // the add picks B; the panel compared comes from Layer A
                f->panel->frameNow();
            }
            (void) f->panel->clickForMcp(tab);
            f->panel->frameNow();
        }
        return f;
    }

    /** D580: the graphics device lost for real in this process, by JUCE's own path for an adapter change. */
    void deviceLost()
    {
        beginTest("A graphics device lost by JUCE's own adapter change: every picture back whole (D580)");
        {
            juce::Image probe(juce::Image::ARGB, 4, 4, true, juce::NativeImageType());
            if (! probe.setBackupEnabled(false))
            {
                logMessage("no Direct2D image here: the device loss is not tried");
                return;
            }
        }
        // its own panel, built as the fresh ones are: nothing left by the other checks, nothing left for them
        const auto own = fresh("tab.layerA");
        expect(own->panel != nullptr, "its own panel");
        if (own->panel == nullptr)
            return;
        PanelEditor* const lp = own->panel;
        SynthAudioProcessor* const ls = own->synth.get();
        auto& board = lp->board();
        // every picture on the card: both layers' and the Matrix's ground, every section, the switches' shadows
        for (const char* tab : { "tab.layerB", "tab.matrix", "tab.layerA" })
        {
            (void) lp->clickForMcp(tab);
            lp->frameNow();
            (void) cardPicture(board);
        }
        const auto compareFresh = [this, &board, lp, ls](const char* tab, const juce::String& what)
        {
            // from Layer A, as the fresh panel comes to the tab (the Matrix shows the layer it was opened from)
            (void) lp->clickForMcp("tab.layerA");
            lp->frameNow();
            (void) lp->clickForMcp(tab);
            lp->frameNow();
            // 0.32.0: the warm-up's tab.layerB added an Init layer B where the sound had none; the fresh panel the same
            const auto f = fresh(tab, ! ls->getInterfaceModel().layerEmpty(1));
            expect(f->panel != nullptr, "a fresh panel");
            if (f->panel == nullptr)
                return;
            // a standing notice (a MIDI controller found as a panel opens) goes by the clock: none on either
            for (auto* p : { lp, f->panel })
            {
                p->board().hintLine().setNotice({}, 0, false, false);
                p->frameNow();
            }
            const auto after = cardPicture(board);
            const int n = differing(after, cardPicture(f->panel->board()));
            logMessage(what + ", " + juce::String(tab) + ": " + juce::String(n) + " pixels differ from a fresh panel's");
            expectEquals(n, 0, what + ", " + tab + ": the same pixels as a fresh panel");
            f->panel->board().setShowingForTesting(false);
        };
        const auto lose = [](int times)
        {
            const int lost0 = coolsynth::kit::KeptImages::lostForTesting, shadows0 = coolsynth::kit::pathShadowsMade();
            int released = 0;
            for (int i = 0; i < times; ++i)
                released += coolsynth::testing::loseGraphicsDevices();
            return std::make_tuple(released, lost0, shadows0);
        };

        // no loss yet: the comparison itself gives no difference
        compareFresh("tab.matrix", "before any loss");
        compareFresh("tab.layerA", "before any loss");
        // one loss: the whole panel on each tab against a fresh panel's
        {
            const auto [released, lost0, shadows0] = lose(1);
            compareFresh("tab.layerA", "after one loss");
            const int lost = coolsynth::kit::KeptImages::lostForTesting - lost0, shadows = coolsynth::kit::pathShadowsMade() - shadows0;
            logMessage("one loss: " + juce::String(released) + " adapters released and made anew; " + juce::String(lost) + " kept pictures found lost and drawn anew, "
                       + juce::String(shadows) + " shadows blurred anew");
            expect(released > 0, "JUCE released its adapters");
            expect(lost > 0, "the kept pictures were found lost");
            compareFresh("tab.layerB", "after one loss");
            compareFresh("tab.matrix", "after one loss");
            compareFresh("tab.layerA", "after one loss, back");
        }
        // two losses one after the other, nothing drawn between
        {
            const auto [released, lost0, shadows0] = lose(2);
            compareFresh("tab.layerA", "after two losses");
            logMessage("two losses: " + juce::String(released) + " adapters released; " + juce::String(coolsynth::kit::KeptImages::lostForTesting - lost0)
                       + " kept pictures drawn anew");
            compareFresh("tab.layerB", "after two losses");
            compareFresh("tab.layerA", "after two losses, back");
        }
        // the Matrix list's scroll in place right after a loss: the lost picture is not drawn into, it is made anew
        {
            auto& routings = ls->getModRoutings();
            const int sources[] = { static_cast<int>(sv3::ModSource::lfo1), static_cast<int>(sv3::ModSource::lfo2), static_cast<int>(sv3::ModSource::glfo1),
                                    static_cast<int>(sv3::ModSource::velocity) };
            const juce::StringArray targets { "pA.g1.p1", "pA.p1.p1", "pA.p1.p2", "pA.p2.p1" };
            for (int s = 0; s < 4; ++s)
                for (int d = 0; d < 4; ++d)
                    (void) routings.add(0, sources[s], targets[d], 0.2f);
            (void) lp->clickForMcp("tab.matrix");
            (void) lp->clickForMcp("matrix.list");
            lp->frameNow();
            (void) cardPicture(board);
            auto& m = board.matrix();
            for (const float notch : { -1.0f, 1.0f })
            {
                (void) lose(1);
                const int parts0 = coolsynth::kit::KeptImages::partsRedrawnForTesting;
                const auto now = juce::Time::getCurrentTime();
                m.mouseWheelMove(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), m.getLocalBounds().getCentre().toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                  &m, &m, now, {}, now, 1, false),
                                 juce::MouseWheelDetails { 0.0f, notch, false, false, false });
                lp->frameNow();
                const auto scrolled = cardPicture(board);
                expectEquals(coolsynth::kit::KeptImages::partsRedrawnForTesting - parts0, 0, "a lost picture is not drawn into in place");
                m.remake();
                const int n = differing(scrolled, cardPicture(board));
                logMessage("a Matrix notch right after a loss: " + juce::String(n) + " pixels differ from the Matrix made anew");
                expectEquals(n, 0, "a notch after a loss: the same pixels as the Matrix made anew");
            }
            (void) lp->clickForMcp("tab.layerA");
            while (ls->undo())
                ;
            lp->frameNow();
        }
        lp->board().setShowingForTesting(false);
    }

    static int differing(const juce::Image& a, const juce::Image& b)
    {
        if (a.getBounds() != b.getBounds())
            return -1;
        const juce::Image::BitmapData da(a, juce::Image::BitmapData::readOnly), db(b, juce::Image::BitmapData::readOnly);
        int n = 0, most = 0;
        juce::Rectangle<int> box;
        for (int y = 0; y < a.getHeight(); ++y)
            for (int x = 0; x < a.getWidth(); ++x)
                if (const auto ca = da.getPixelColour(x, y), cb = db.getPixelColour(x, y); ca != cb)
                {
                    ++n;
                    box = box.isEmpty() ? juce::Rectangle<int>(x, y, 1, 1) : box.getUnion({ x, y, 1, 1 });
                    for (const int d : { ca.getRed() - cb.getRed(), ca.getGreen() - cb.getGreen(), ca.getBlue() - cb.getBlue(), ca.getAlpha() - cb.getAlpha() })
                        most = juce::jmax(most, std::abs(d));
                }
        // where they differ and by how much, in the log, so a run on another system (the Mac's) says it without its pictures
        if (n > 0)
            juce::Logger::writeToLog("    differing pixels: " + juce::String(n) + " within " + box.toString() + " (at 1.75, the board's "
                                     + (box.toFloat() / 1.75f).getSmallestIntegerContainer().toString() + "), at most " + juce::String(most) + " apart in a channel");
        return n;
    }

    void lostDevice()
    {
        beginTest("A kept picture lost on the graphics card is drawn anew, the same pixels");
        // JUCE's state as contentLost reads it: a Direct2D image drawn without its main-memory copy needs a backup and can
        // make one (not lost); a software image never counts as lost
        {
            juce::Image native(juce::Image::ARGB, 16, 16, true, juce::NativeImageType());
            const bool gpu = native.setBackupEnabled(false);
            {
                juce::Graphics g(native);
                g.fillAll(juce::Colours::red);
            }
            expect(! coolsynth::kit::contentLost(native), "a picture on a working graphics card is not lost");
            if (gpu)
                if (auto* b = native.getPixelData()->getBackupExtensions())
                    expect(b->needsBackup() && b->canBackup(), "drawn on the card alone: main memory behind, the card's copy there");
            expect(! coolsynth::kit::contentLost(juce::Image(juce::Image::ARGB, 4, 4, true, juce::SoftwareImageType())), "a software image is never lost");
        }
        const auto before = picture();
        int sections = 0;
        everySection(panel->board(), [&sections](coolsynth::panel::Section& s) {
            if (s.keptCount() > 0)
                ++sections;
            s.loseKeptForTesting();
        });
        const int lost0 = coolsynth::kit::KeptImages::lostForTesting, made0 = coolsynth::kit::KeptImages::madeForTesting;
        const auto after = picture();
        const int lost = coolsynth::kit::KeptImages::lostForTesting - lost0, made = coolsynth::kit::KeptImages::madeForTesting - made0;
        expect(lost > 0 && made >= lost, "the lost pictures drawn anew: " + juce::String(lost) + " lost, " + juce::String(made) + " made, of "
                                             + juce::String(sections) + " sections holding pictures");
        expectEquals(differing(before, after), 0, "the same pixels after");
    }

    void tabSeenBefore()
    {
        beginTest("A tab seen before: the editor's ground shown without drawing it again");
        for (const char* tab : { "tab.layerA", "tab.layerB", "tab.layerA", "tab.layerB" })
        {
            (void) panel->clickForMcp(tab);
            panel->frameNow();
            (void) picture();
        }
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();
        auto& editorGround = panel->board().editor();
        const int kept0 = editorGround.keptCount(), made0 = coolsynth::kit::KeptImages::madeForTesting;
        // the editor alone painted at the same scale: its picture comes from what was kept
        juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(editorGround.getWidth()) * 1.75f),
                          juce::roundToInt(static_cast<float>(editorGround.getHeight()) * 1.75f), true, juce::SoftwareImageType());
        {
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            editorGround.paintEntireComponent(g, false);
        }
        expectEquals(coolsynth::kit::KeptImages::madeForTesting - made0, 0, "back on layer A: no picture made for the editor's ground");
        // 0.33.0: the navigation left the editor's section for the title bar, so both layers' ground is one picture
        expect(kept0 >= 1, "the layers' picture kept: " + juce::String(kept0));
        // the same pixels as a picture made anew
        const auto kept = picture();
        editorGround.remake();
        expectEquals(differing(kept, picture()), 0, "the kept picture and one made anew: the same pixels");
    }

    void scrollNotch()
    {
        beginTest("A Matrix list notch draws the list again in place, no picture made, the same pixels");
        auto& routings = synth->getModRoutings();
        const int sources[] = { static_cast<int>(sv3::ModSource::lfo1), static_cast<int>(sv3::ModSource::lfo2), static_cast<int>(sv3::ModSource::glfo1),
                                static_cast<int>(sv3::ModSource::velocity) };
        const juce::StringArray targets { "pA.g1.p1", "pA.p1.p1", "pA.p1.p2", "pA.p2.p1" };
        for (int s = 0; s < 4; ++s)
            for (int d = 0; d < 4; ++d)
                (void) routings.add(0, sources[s], targets[d], 0.2f);
        (void) panel->clickForMcp("tab.matrix");
        (void) panel->clickForMcp("matrix.list");
        panel->frameNow();
        (void) picture();
        auto& m = panel->board().matrix();
        for (const float notch : { -1.0f, -1.0f, 1.0f })
        {
            const int made0 = coolsynth::kit::KeptImages::madeForTesting, parts0 = coolsynth::kit::KeptImages::partsRedrawnForTesting;
            const auto now = juce::Time::getCurrentTime();
            m.mouseWheelMove(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), m.getLocalBounds().getCentre().toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &m,
                                              &m, now, {}, now, 1, false),
                             juce::MouseWheelDetails { 0.0f, notch, false, false, false });
            panel->frameNow();
            const auto scrolled = picture();
            expectEquals(coolsynth::kit::KeptImages::madeForTesting - made0, 0, "no picture made for the notch");
            expectEquals(coolsynth::kit::KeptImages::partsRedrawnForTesting - parts0, 1, "the list drawn again in place");
            m.remake();
            expectEquals(differing(scrolled, picture()), 0, "the same pixels as the Matrix made anew");
        }
        (void) panel->clickForMcp("tab.layerA");
        while (synth->undo())
            ;
        panel->frameNow();
    }

    void dragTick()
    {
        beginTest("A drag step: the linked knob and an idle state follow in the same frame");
        auto& board = panel->board();
        auto* egInt = dynamic_cast<Knob*>(board.map().find("card.A.EG.knob.3"));
        auto* env = dynamic_cast<Knob*>(board.map().find("card.A.P1.knob.2"));
        auto* on = synth->getValueTreeState().getParameter("pA.p1.on");
        expect(egInt != nullptr && env != nullptr && on != nullptr, "EG int, the filter's Env and its switch");
        if (egInt == nullptr || env == nullptr || on == nullptr)
            return;
        const auto down = egInt->centre();
        egInt->mouseDown(mouseAt(*egInt, down, down, false));
        for (int step = 1; step <= 3; ++step)
        {
            const auto e = mouseAt(*egInt, { down.x, down.y - 6.0f * static_cast<float>(step) }, down, true);
            egInt->mouseDrag(e);
            static_cast<juce::Component&>(board).mouseDrag(e);
            panel->frameNow();
            expectEquals(env->valueText(), egInt->valueText(), "the filter's Env follows in the same frame");
        }
        on->setValueNotifyingHost(0.0f);
        {
            const auto e = mouseAt(*egInt, { down.x, down.y - 30.0f }, down, true);
            egInt->mouseDrag(e);
            static_cast<juce::Component&>(board).mouseDrag(e);
        }
        panel->frameNow();
        expect(egInt->idle(), "the filter switched off during the drag: EG int idle in the same frame: " + egInt->idleWords());
        egInt->mouseUp(mouseAt(*egInt, down, down, true));
        on->setValueNotifyingHost(1.0f);
        while (synth->undo())
            ;
        panel->frameNow();
    }
};

static FasterPanelTests fasterPanelTests;
