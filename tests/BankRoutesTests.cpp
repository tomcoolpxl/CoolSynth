// 0.12.1 (TODO 66): Juno Pad and Deep Field held their master effect routes once in each layer (fx and b.fx), from
// when each layer had its own macros. The engine adds both, so the sound was right, but the Matrix listed each route
// twice. Now layer A holds each route with the two amounts added. Two groups: no factory sound holds one master route
// (the same source to the same master effect setting) in both layers, and the Matrix's rows (Matrix::linesNow lists
// ModRoutings::rows one to one) hold each of the two sounds' master routes once, in layer A, at the added amounts.
// COOLSYNTH_BANK_FOLDER=<folder> walks the .csbank files in that folder instead of the built-in bank, to see both
// groups refuse 0.12.0's files. Processors on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <vector>

#include <juce_core/juce_core.h>

#include "interface/ModRoutings.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/Modulation.h"

namespace
{
namespace bankRoutes
{
    namespace pv3 = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::presets::BankPreset;

    /** The built-in bank, or with COOLSYNTH_BANK_FOLDER set the bank files in that folder; parse errors into `problems`. */
    std::vector<BankPreset> soundsToWalk(juce::StringArray& problems)
    {
        std::vector<BankPreset> out;
        const auto folder = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_BANK_FOLDER", {});
        if (folder.isEmpty())
        {
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                out.push_back(coolsynth::presets::getFactoryPreset(i));
            return out;
        }
        for (const auto& file : juce::File(folder).findChildFiles(juce::File::findFiles, false, "*.csbank"))
        {
            auto parsed = coolsynth::presets::parseBankFile(file.loadFileAsString(), file.getFileName());
            problems.addArray(parsed.errors);
            for (auto& preset : parsed.presets)
                out.push_back(std::move(preset));
        }
        return out;
    }

    juce::String entryOf(const BankPreset& preset, const juce::String& id)
    {
        for (const auto& entry : preset.entries)
            if (entry.parameterId == id)
                return entry.text;
        return {};
    }

    /** A layer's routes to a master effect's setting, each as "source -> destination". */
    juce::StringArray masterRoutes(const BankPreset& preset, pv3::Part part)
    {
        juce::StringArray out;
        for (int route = 1; route <= sv3::effectRouteCount; ++route)
        {
            const auto source = entryOf(preset, pv3::effectRouteParameterId(part, route, "src"));
            const auto target = entryOf(preset, pv3::effectRouteParameterId(part, route, "dst"));
            if (source.isNotEmpty() && source != "Off" && sv3::effectDestination::isMaster(pv3::effectDestinationNames().indexOf(target)))
                out.add(source + " -> " + target);
        }
        return out;
    }

    /** Each route of `preset` that layer B holds as well. */
    juce::StringArray routesInBothLayers(const BankPreset& preset)
    {
        juce::StringArray out;
        const auto inB = masterRoutes(preset, pv3::Part::b);
        for (const auto& route : masterRoutes(preset, pv3::Part::a))
            if (inB.contains(route))
                out.add(route);
        return out;
    }
}
}

class BankMasterRoutesTests final : public juce::UnitTest
{
public:
    BankMasterRoutesTests() : juce::UnitTest("Factory bank (0.12.1): no master effect route in both layers of one sound", "Presets") {}

    void runTest() override
    {
        beginTest("The rule finds a route written in both layers");
        findsADoubledRoute();
        beginTest("No factory sound holds one master effect route in both layers");
        walkTheBank();
    }

private:
    void findsADoubledRoute()
    {
        const auto parsed = coolsynth::presets::parseBankFile("[Twice]\nroom = Test\nkind = Pad\nparts = stack\n"
                                                              "g1 = VA shape=saw\nb.g1 = VA shape=saw\nf1 = Reverb size=0.5\n"
                                                              "macros = names=Swell\n"
                                                              "fx = src=macro1 dst=f1.size amount=0.1\n"
                                                              "b.fx = src=macro1 dst=f1.size amount=0.1\n", "test.csbank");
        expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
        expectEquals(static_cast<int>(parsed.presets.size()), 1);
        if (parsed.presets.size() == 1)
            expectEquals(bankRoutes::routesInBothLayers(parsed.presets.front()).size(), 1);
    }

    void walkTheBank()
    {
        juce::StringArray problems;
        const auto sounds = bankRoutes::soundsToWalk(problems);
        expect(problems.isEmpty(), problems.joinIntoString("\n"));
        expect(sounds.size() > 1, "no sounds to walk");
        int withRoutes = 0;
        for (const auto& sound : sounds)
        {
            if (! bankRoutes::masterRoutes(sound, bankRoutes::pv3::Part::a).isEmpty()
                || ! bankRoutes::masterRoutes(sound, bankRoutes::pv3::Part::b).isEmpty())
                ++withRoutes;
            for (const auto& route : bankRoutes::routesInBothLayers(sound))
                expect(false, sound.category + ": " + sound.name + " holds " + route + " in both layers: the engine adds both "
                              "and the Matrix lists it twice; give layer A the two amounts added");
        }
        logMessage("  " + juce::String(static_cast<int>(sounds.size())) + " sounds walked, " + juce::String(withRoutes)
                   + " with master effect routes");
    }
};

class MatrixMasterRoutesOnceTests final : public juce::UnitTest
{
public:
    MatrixMasterRoutesOnceTests() : juce::UnitTest("Matrix (0.12.1): Juno Pad's and Deep Field's master routes listed once", "Interface") {}

    void runTest() override
    {
        beginTest("Juno Pad: Swell to the reverb's size, Swirl to the chorus's rate and depth, once each, in layer A");
        listedOnce("Juno Pad", { { sv3Macro(3), "Size", 0.2f }, { sv3Macro(4), "Rate", 0.16f }, { sv3Macro(4), "Depth", 0.3f } });
        beginTest("Deep Field: Swell to the reverb's size once, in layer A");
        listedOnce("Deep Field", { { sv3Macro(3), "Size", 0.1f } });
    }

private:
    using BankPreset = coolsynth::presets::BankPreset;

    struct Expected
    {
        int source;
        juce::String setting;
        float amount;
    };

    static int sv3Macro(int oneBased)
    {
        return static_cast<int>(bankRoutes::sv3::ModSource::macro1) + oneBased - 1;
    }

    void listedOnce(const juce::String& soundName, const std::vector<Expected>& expected)
    {
        juce::StringArray problems;
        const auto sounds = bankRoutes::soundsToWalk(problems);
        const BankPreset* sound = nullptr;
        for (const auto& candidate : sounds)
            if (candidate.name == soundName)
                sound = &candidate;
        expect(sound != nullptr, soundName + " is not in the bank");
        if (sound == nullptr)
            return;

        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto refused = coolsynth::presets::applyFactoryPreset(synth->getValueTreeState(), *sound);
        expect(refused.isEmpty(), refused.joinIntoString("\n"));
        std::vector<coolsynth::ui::RoutingRow> master;
        for (const auto& row : synth->getModRoutings().rows())
            if (row.kind == coolsynth::ui::RoutingRow::Kind::effectRoute && row.targetTag.startsWith("F"))
            {
                logMessage("  " + soundName + ": layer " + juce::String(row.layer) + ", source " + juce::String(row.source) + " to '"
                           + row.targetName + "' at " + juce::String(row.amount, 4));
                master.push_back(row);
            }
        expectEquals(static_cast<int>(master.size()), static_cast<int>(expected.size()), soundName + ": the Matrix's master rows");
        for (const auto& want : expected)
        {
            int found = 0;
            for (const auto& row : master)
                if (row.source == want.source && row.targetName.endsWith(want.setting))
                {
                    ++found;
                    expectEquals(row.layer, 0, soundName + " " + want.setting + ": layer A holds it");
                    expectWithinAbsoluteError(row.amount, want.amount, 1.0e-4f, soundName + " " + want.setting + ": the two amounts added");
                }
            expectEquals(found, 1, soundName + " " + want.setting + ": listed once");
        }
    }
};

static BankMasterRoutesTests bankMasterRoutesTests;
static MatrixMasterRoutesOnceTests matrixMasterRoutesOnceTests;
