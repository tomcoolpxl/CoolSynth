// 0.25.0 (D604, D605, D606): the views (Controls, Play, Editor, Keys) kept per computer with the old keys read once;
// the top card's sliders on their old settings (set by the MCP, no setting added). Processors on the heap, each check
// in a member function of its own (MSVC Debug frames).
// 0.32.0 (D647): Play and Editor are one pair, exactly one on, so the views' combinations are 8 (Controls, the pair,
// Keys), not 16.

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/ViewState.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"

#if JUCE_MSVC
 #define R250_TEST_APART __declspec(noinline)
#else
 #define R250_TEST_APART
#endif

namespace
{
namespace r250
{
    namespace ids = coolsynth::parameters::ids;

    // the top card's sliders' settings; 0.25.0 had six, 0.34.0 (D667) keeps Brightness and Space in the low row
    // (Balance, Detune, Spread and Glide went to the Layer lane)
    const std::array<const char*, 2> sliderSettings { ids::brightness, ids::space };
} // namespace r250
} // namespace

// ---- The views kept ------------------------------------------------------------------------------------------------

class ViewSwitch0250Tests final : public juce::UnitTest
{
public:
    ViewSwitch0250Tests() : juce::UnitTest("View switch (0.25.0)", "Interface") {}

    void runTest() override
    {
        keptPerComputer();
        oldKeys();
    }

private:
    R250_TEST_APART void keptPerComputer()
    {
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-0250-views.settings");
        // 0.32.0 (D647): Play and Editor a pair, exactly one on: the 8 states there are; a state with both or neither
        // reads back as the Editor (below)
        for (int mask = 0; mask < 8; ++mask)
        {
            const bool c = (mask & 1) != 0, p = (mask & 2) != 0, e = ! p, k = (mask & 4) != 0;
            beginTest("Kept per computer and read back: Controls " + juce::String(c ? "on" : "off") + ", Play " + (p ? "on" : "off") + ", Editor "
                      + (e ? "on" : "off") + ", Keys " + (k ? "on" : "off"));
            file.deleteFile();
            {
                juce::PropertiesFile options(file, juce::PropertiesFile::Options());
                // an older version's keys there before: written over, taken out
                options.setValue("view.pinnedOpen", ! c);
                options.setValue("view.closedMacrosShown", ! c);
                coolsynth::ui::ViewState view;
                view.macrosOpen = c;
                view.playOpen = p;
                view.lidOpen = e;
                view.keysFolded = ! k;
                coolsynth::ui::storeViewState(view, options);
                expect(! options.containsKey("view.pinnedOpen") && ! options.containsKey("view.closedMacrosShown"), "the old keys taken out");
                expect(options.containsKey("view.controlsShown") && options.containsKey("view.playShown") && options.containsKey("view.editorShown"),
                       "the four views' keys");
                coolsynth::ui::ViewState back;
                back.macrosOpen = ! c;
                back.playOpen = ! p;
                back.lidOpen = ! e;
                back.keysFolded = k;
                coolsynth::ui::restoreViewState(back, options);
                expect(back.macrosOpen == c && back.playOpen == p && back.lidOpen == e && back.keysFolded == ! k, "read back as kept");
            }
            file.deleteFile();
        }
        beginTest("Kept with Play and Editor both on or both off (before 0.32.0): read back as the Editor");
        for (const bool both : { true, false })
        {
            file.deleteFile();
            {
                juce::PropertiesFile options(file, juce::PropertiesFile::Options());
                options.setValue("view.playShown", both);
                options.setValue("view.editorShown", both);
                coolsynth::ui::ViewState back;
                back.playOpen = true;
                back.lidOpen = false;
                coolsynth::ui::restoreViewState(back, options);
                expect(back.lidOpen && ! back.playOpen, juce::String(both ? "both" : "neither") + " kept: the Editor");
            }
            file.deleteFile();
        }
    }

    R250_TEST_APART void oldKeys()
    {
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-0250-oldkeys.settings");
        struct Case
        {
            int pinnedOpen, closedMacrosShown; // -1: not kept
            bool controls;
        };
        for (const auto& c : { Case { 0, 1, false }, Case { 1, 0, false }, Case { 0, 0, false }, Case { 1, 1, true }, Case { -1, -1, true }, Case { -1, 0, false }, Case { 0, -1, false } })
        {
            const auto words = "view.pinnedOpen " + juce::String(c.pinnedOpen < 0 ? "not kept" : c.pinnedOpen == 1 ? "true" : "false") + ", view.closedMacrosShown "
                               + (c.closedMacrosShown < 0 ? "not kept" : c.closedMacrosShown == 1 ? "true" : "false");
            beginTest("An older version's keys (" + words + "): Controls " + (c.controls ? "on" : "off") + ", Play off, Editor on");
            file.deleteFile();
            {
                juce::PropertiesFile options(file, juce::PropertiesFile::Options());
                if (c.pinnedOpen >= 0)
                    options.setValue("view.pinnedOpen", c.pinnedOpen == 1);
                if (c.closedMacrosShown >= 0)
                    options.setValue("view.closedMacrosShown", c.closedMacrosShown == 1);
                options.setValue("view.keysFolded", true);
                coolsynth::ui::ViewState view;
                view.macrosOpen = ! c.controls;
                view.playOpen = true;
                view.lidOpen = false;
                coolsynth::ui::restoreViewState(view, options);
                expect(view.macrosOpen == c.controls, words + ": Controls");
                expect(! view.playOpen, words + ": Play hidden at first");
                expect(view.lidOpen, words + ": the lid was never kept, so Editor shown");
                expect(view.keysFolded, words + ": the keys' fold is Keys");
                // once kept by this version, its own key wins over the old ones
                options.setValue("view.controlsShown", ! c.controls);
                coolsynth::ui::restoreViewState(view, options);
                expect(view.macrosOpen == ! c.controls, words + ": view.controlsShown read before the old keys");
            }
            file.deleteFile();
        }
    }
};

static ViewSwitch0250Tests viewSwitch0250Tests;

// ---- The sliders' settings -----------------------------------------------------------------------------------------

class Sliders0250Tests final : public juce::UnitTest
{
public:
    Sliders0250Tests() : juce::UnitTest("Sliders (0.25.0)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        auto synth = std::make_unique<SynthAudioProcessor>();
        fromTheMcp(*synth);
        nothingAdded(*synth);
    }

private:
    R250_TEST_APART void fromTheMcp(SynthAudioProcessor& synth)
    {
        beginTest("set_values through the MCP sets the sliders' settings by their ids");
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(synth, [] { return static_cast<juce::Component*>(nullptr); }, nullptr), nullptr);
        for (std::size_t j = 0; j < r250::sliderSettings.size(); ++j)
        {
            const juce::String id = r250::sliderSettings[j];
            auto* p = synth.getValueTreeState().getParameter(id);
            if (p == nullptr)
            {
                expect(false, id);
                continue;
            }
            p->setValueNotifyingHost(0.5f);
            const auto text = p->getText(0.25f, 64);
            auto* values = new juce::DynamicObject();
            values->setProperty(id, text);
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("values", juce::var(values));
            auto* params = new juce::DynamicObject();
            params->setProperty("name", "set_values");
            params->setProperty("arguments", juce::var(arguments));
            auto* message = new juce::DynamicObject();
            message->setProperty("jsonrpc", "2.0");
            message->setProperty("id", 40 + static_cast<int>(j));
            message->setProperty("method", "tools/call");
            message->setProperty("params", juce::var(params));
            const auto reply = server.handleMessage(juce::var(message));
            const auto said = reply["result"]["content"][0]["text"].toString();
            logMessage(id + ": set_values = " + text + ": " + said.substring(0, 120));
            expect(! static_cast<bool>(reply["result"]["isError"]), id + ": " + said.substring(0, 120));
            // 0.25.0: check on the first run (the text read back lands on the value it was written from)
            expectWithinAbsoluteError(p->getValue(), 0.25f, 0.02f, id + ": its setting at " + p->getCurrentValueAsText());
            p->setValueNotifyingHost(p->getDefaultValue());
        }
    }

    R250_TEST_APART void nothingAdded(SynthAudioProcessor& synth)
    {
        beginTest("Nothing added to the host's list: as many parameters as the list of 0.9.5 holds");
        juce::StringArray kept;
        kept.addLines(juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/host-parameters-0.9.5.txt").loadFileAsString());
        kept.removeEmptyStrings();
        int settings = 0;
        for (const auto& line : kept)
            if (! line.startsWith("program"))
                ++settings;
        expect(settings > 1000, "the 0.9.5 list read");
        expectEquals(synth.getParameters().size(), settings, "the host's parameters");
    }
};

static Sliders0250Tests sliders0250Tests;
