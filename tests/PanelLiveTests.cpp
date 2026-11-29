// The panel's live parts (D375, interface package WP08's second part, docs/design/interface-packages/WP08-live-parts.md):
// the source strip, the modulator row, live dots and the "Out" meter. Group "Panel". The processors and editors live on
// the heap (MSVC Debug frames).

#include <algorithm>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Rack.h"
#include "presets/FactoryPresets.h"

namespace
{
    int presetIndex(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    /** The median of nine paints of `area` of the board, in ms, the software renderer at 175 % (as the other panel tests). */
    double boardPaintMs(juce::Component& board, const juce::RectangleList<int>& area)
    {
        std::vector<double> ms;
        for (int i = 0; i < 9; ++i)
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(board.getWidth()) * 1.75f),
                              juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            g.reduceClipRegion(area);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            board.paintEntireComponent(g, false);
            ms.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
        }
        std::sort(ms.begin(), ms.end());
        return ms[ms.size() / 2];
    }

    /** Every slot of layer A filled (as "Panel: the rack, worked" fills them): three sources, three shapers, twelve effects. */
    void fillEverySlot(SynthAudioProcessor& synth)
    {
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        const auto fill = [&](int section, int slot, const juce::String& type)
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(model.slotsOf(section, 0)[static_cast<std::size_t>(slot)].typeId));
            if (choice != nullptr)
                model.setSlotType(0, section, slot, choice->choices.indexOf(type));
        };
        const juce::StringArray sources { "Noise", "Modal", "Kick" }, shapers { "Crusher", "Comb", "Drive" };
        const juce::StringArray effects { "Drive", "LoFi", "Phaser", "Flanger", "Chorus", "Compressor", "Pump", "Grain", "Room", "Pitch", "Stutter", "Delay" };
        for (int i = 0; i < 3; ++i)
        {
            fill(0, i, sources[i]);
            fill(1, i, shapers[i]);
        }
        for (int i = 0; i < 12; ++i)
            fill(3, i, effects[i]);
    }
}

class PanelLiveTests final : public juce::UnitTest
{
public:
    PanelLiveTests() : juce::UnitTest("Panel: the live parts", "Interface") {}

    void runTest() override
    {
        beginTest("The first measure: three moving parts far apart, repainted as three rectangles and as the one that holds them");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        {
            fillEverySlot(*synth);
            panel->frameNow();
            const int editorTop = board.rack().editorTop();
            // a chip's mark at the strip's left, a knob's dot at the effects row's far right end, the "Out" meter's cells
            // (stand-ins at their places while the parts are not built: what a repaint of each place costs)
            const juce::Rectangle<int> chip { 73, editorTop + 414, 114, 40 };
            const juce::Rectangle<int> knob { 1205, editorTop + 290 + 26, 50, 50 };
            const juce::Rectangle<int> meter { 1074, 57 + 20, 45, 86 };
            juce::RectangleList<int> three;
            three.add(chip);
            three.add(knob);
            three.add(meter);
            const auto joined = three.getBounds();
            boardPaintMs(board, joined); // kept images made at this scale once
            const double threeMs = boardPaintMs(board, three);
            const double joinedMs = boardPaintMs(board, joined);
            // the frame's bookkeeping with every slot filled and nothing changing
            board.setShowingForTesting(true);
            double now = 50.0;
            std::vector<double> frames;
            for (int i = 0; i < 31; ++i)
            {
                now += 1.0 / 60.0;
                const double t0 = juce::Time::getMillisecondCounterHiRes();
                board.frame(now);
                frames.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
            }
            board.setShowingForTesting(false);
            std::sort(frames.begin(), frames.end());
            logMessage("the first measure (ms, median of 9, software renderer at 175 %, every slot filled): three parts far apart repainted as three "
                       "rectangles " + juce::String(threeMs, 2) + ", as the one rectangle that holds them (" + joined.toString() + ", as macOS joins them) "
                       + juce::String(joinedMs, 2) + "; a quiet frame's bookkeeping, median of 31, " + juce::String(frames[frames.size() / 2] * 1000.0, 1) + " us");
            synth->setCurrentProgram(presetIndex("Supersaw"));
            panel->frameNow();
        }

        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        editor.reset();
    }
};

static PanelLiveTests panelLiveTests;
