#pragma once

#include <juce_core/juce_core.h>

/*
    For the test program and the command-line tools, never for the app or the plugins: one shard of a list, so GitHub's
    "Sound runs" (.github/workflows/sound-runs.yml, docs/design/interface-packages/WP20-sound-runs-on-github.md) can
    spread a run over several runners. "k/n" takes the items whose place in the list is k-1 modulo n; the n shards
    together take every item once. Unset, it takes every item, so a run without it does what it always did.

    COOLSYNTH_SOUND_SHARD shards the factory sounds (the click detector, determinism); the levelling tool takes the
    same as --shard k/n; COOLSYNTH_TEST_SHARD shards the test program's groups.
*/
namespace coolsynth::diag
{
    struct Shard
    {
        juce::String text; // as given
        int k = 1, n = 1;
        bool set = false;   // given at all
        bool valid = true;  // given as k/n with 1 <= k <= n

        [[nodiscard]] static Shard parse(const juce::String& given)
        {
            Shard s;
            s.text = given.trim();
            if (s.text.isEmpty())
                return s;
            s.set = true;
            const auto k = s.text.upToFirstOccurrenceOf("/", false, false).trim();
            const auto n = s.text.fromFirstOccurrenceOf("/", false, false).trim();
            s.valid = s.text.contains("/") && k.isNotEmpty() && n.isNotEmpty() && k.containsOnly("0123456789") && n.containsOnly("0123456789");
            if (s.valid)
            {
                s.k = k.getIntValue();
                s.n = n.getIntValue();
                s.valid = s.n >= 1 && s.k >= 1 && s.k <= s.n;
            }
            return s;
        }

        /** COOLSYNTH_SOUND_SHARD, read once. */
        [[nodiscard]] static const Shard& ofSounds()
        {
            static const Shard shard = parse(juce::SystemStats::getEnvironmentVariable("COOLSYNTH_SOUND_SHARD", {}));
            return shard;
        }

        /** A value that is not k/n takes nothing, so the run counts 0 and the workflow fails, rather than every item in
            every shard. */
        [[nodiscard]] bool takes(int index) const noexcept { return valid && index >= 0 && index % n == k - 1; }

        /** True with no shard or in the first: the parts that play no factory sound by its place run there only. */
        [[nodiscard]] bool first() const noexcept { return ! set || (valid && k == 1); }

        /** The line the workflow reads, "sound shard 2/4: 52 of 209 sounds". */
        [[nodiscard]] juce::String note(int taken, int total) const
        {
            return "sound shard " + (valid ? juce::String(k) + "/" + juce::String(n) : "'" + text + "' (not k/n, nothing taken)") + ": "
                   + juce::String(taken) + " of " + juce::String(total) + " sounds";
        }
    };
}
