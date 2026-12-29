#pragma once

#include <algorithm>
#include <cmath>

/*
    A chain chip's level bar (0.10.2, WP32 "The reference levels" and "The drawing's measures"): what the bar shows of
    one stage's peaks from the live record, 30 times a second. The bar rises at once and falls as the "Out" meter does;
    its peak tick is held a second, then falls with the bar; a stage quiet while notes play is silent, nothing playing is
    at rest. Plain numbers, no drawing: the Play strip draws it, the tests feed it.
*/
namespace coolsynth::ui
{
    /** The reference levels, in this one place: WP32's starting points, for bundle 6 to tune on renders of the factory
        bank (amber on at most about a quarter of the voice stages while a typical chord plays; if more, move
        voiceFullScale, not hardDb). */
    namespace levels
    {
        // G1 to P3 read each voice on its own before its Amp (fork 1 A): 0 dB on the bar is 2.0 a side, 6 dB above the
        // full scale the Ladder, the SVF and the Drive processor are designed around, so amber starts at 1.0
        inline constexpr float voiceFullScale = 2.0f;
        // the Amp, the inserts and the master effects read the bus: 0 dB is 1.0, 0 dBFS
        inline constexpr float busFullScale = 1.0f;
        // the bar's scale, straight in dB; amber from hardDb on both scales (-6 dB sits at 77.8 % of the bar)
        inline constexpr float barLowDb = -48.0f, barHighDb = 6.0f, hardDb = -6.0f;
        // silent: notes playing and the stage under silentDb for silentSeconds
        inline constexpr float silentDb = -60.0f;
        inline constexpr double silentSeconds = 0.5;
        // the peak tick held this long, as on every bar and meter
        inline constexpr double peakHoldSeconds = 1.0;
        // the fall: 20 dB in 1.7 s, as the "Out" meter's (IEC 60268-10 Type I), so a chip and its fader agree
        inline constexpr float fallDbPerSecond = 20.0f / 1.7f;
        // the floor of the numbers kept: silence
        inline constexpr float floorDb = -100.0f;

        // The four faders' meters (WP32 "The drawing's measures"): -60 to 0 dBFS straight in dB, one pixel about one dB;
        // amber from hardDb as the bars; the peak tick held peakHoldSeconds; Volume's clip cell and the others' "over 0
        // dBFS" triangle held lampHoldSeconds (the hold of common clip lamps, as the OUT meter's clip since 0.9.7)
        inline constexpr float meterLowDb = -60.0f, meterHighDb = 0.0f;
        inline constexpr double lampHoldSeconds = 1.5;
        // Volume's value line while its clip is held (the web page's link serves it with the numbers above)
        inline constexpr const char* clipWords = "Clip";
        // while the output limiter alone works (D696, 0.43.0): "Limit" and the dB it takes off ("Limit -6 dB"), from
        // half a dB up, and the hint for both
        inline constexpr const char* limitWords = "Limit";
        inline constexpr float limitShownFromDb = 0.5f;
        inline constexpr const char* limitHint = "The output limiter is holding the level: lower Boost or the volumes";

        /** Where `db` lies up a fader's meter, 0 at its foot, 1 at its top. */
        [[nodiscard]] inline float meterFraction(float db) noexcept
        {
            return std::clamp((db - meterLowDb) / (meterHighDb - meterLowDb), 0.0f, 1.0f);
        }

        /** Where `db` lies along the bar, 0 at its left end, 1 at its right. */
        [[nodiscard]] inline float barFraction(float db) noexcept
        {
            return std::clamp((db - barLowDb) / (barHighDb - barLowDb), 0.0f, 1.0f);
        }
        /** A linear peak on a scale whose 0 dB is `fullScale`, in dB, floorDb for silence. */
        [[nodiscard]] inline float dbOf(float peak, float fullScale) noexcept
        {
            const float ratio = std::abs(peak) / fullScale;
            return ratio > 0.0f ? std::max(floorDb, 20.0f * std::log10(ratio)) : floorDb;
        }
    }

    class LevelBar
    {
    public:
        enum class State
        {
            rest,   // nothing playing: the track only
            lit,    // the fill in the section's colour
            hard,   // past -6 dB: amber beyond the mark, the notch at the fill's end
            silent  // notes playing, the stage quiet: dim words, "Silent", no fill
        };

        /** One record's peak (linear, the largest since the last read) on a scale whose 0 dB is `fullScale`, whether
            the stage's notes are playing, at `now` in seconds. */
        void show(float peak, float fullScale, bool playing, double now) noexcept
        {
            const float seconds = lastAt < 0.0 ? 0.0f : static_cast<float>(std::max(0.0, now - lastAt));
            lastAt = now;
            const float db = levels::dbOf(peak, fullScale);
            const float fall = levels::fallDbPerSecond * seconds;
            shown = std::max(db, std::max(levels::floorDb, shown - fall));
            if (db >= held)
            {
                held = db;
                heldAt = now;
            }
            else if (now - heldAt >= levels::peakHoldSeconds)
                held = std::max(levels::floorDb, held - fall);
            held = std::max(held, shown);
            if (playing && db < levels::silentDb)
            {
                if (quietSince < 0.0)
                    quietSince = now;
            }
            else
                quietSince = -1.0;
            if (playing && quietSince >= 0.0 && now - quietSince >= levels::silentSeconds - 1.0e-9)
                now_ = State::silent;
            else if (! playing && shown <= levels::barLowDb && held <= levels::barLowDb)
                now_ = State::rest;
            else
                now_ = shown >= levels::hardDb ? State::hard : State::lit;
        }

        /** The bar as new: at rest, nothing held. */
        void reset() noexcept { *this = LevelBar {}; }

        [[nodiscard]] State state() const noexcept { return now_; }
        /** The level the bar shows and its peak tick, in dB on its scale (floorDb: nothing). */
        [[nodiscard]] float levelDb() const noexcept { return shown; }
        [[nodiscard]] float peakDb() const noexcept { return held; }
        /** Whether its fill and tick are drawn: lit or hard. */
        [[nodiscard]] bool drawn() const noexcept { return now_ == State::lit || now_ == State::hard; }

        [[nodiscard]] static const char* nameOf(State s) noexcept
        {
            return s == State::rest ? "rest" : s == State::lit ? "lit" : s == State::hard ? "hard" : "silent";
        }

    private:
        float shown = levels::floorDb, held = levels::floorDb;
        double heldAt = -1.0e9, lastAt = -1.0, quietSince = -1.0;
        State now_ = State::rest;
    };
}
