// The faster panel's checks (0.18.2, D577) and the graphics device's loss (D580): a kept picture lost on the graphics
// card drawn anew, and the device lost by JUCE's own adapter change. Group "Interface". The processor and the editor live
// on the heap (MSVC Debug frames). No window: Direct2D images need none, only the graphics device.

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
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
#include "plugin/panel/Rack.h"
#include "synth/v3/Modulation.h"
#include "ui/kit/KeptImages.h"
#include "ui/kit/Draw.h"
#include "GraphicsDeviceLoss.h"
#include <tuple>

namespace
{
    namespace sv3 = coolsynth::synth::v3;

    void everySection(juce::Component& root, const std::function<void(coolsynth::panel::Section&)>& f)
    {
        for (auto* child : root.getChildren())
        {
            if (auto* s = dynamic_cast<coolsynth::panel::Section*>(child))
                f(*s);
            everySection(*child, f);
        }
    }
}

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
};

static FasterPanelTests fasterPanelTests;
