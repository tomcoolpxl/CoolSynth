#pragma once

#include <deque>
#include <optional>

/*
    Tap (0.9.5, D474 option A, WP19 Part 2): the tempo from the times of taps. Two taps set it, then it is the average of
    the intervals between the last four taps (three intervals, as Line 6's tap reads four taps); a pause of two seconds
    or more starts again. The result is held to the app tempo's 40 to 240 BPM. Times in milliseconds, any clock.
*/
namespace coolsynth::ui
{
    class TapTempo final
    {
    public:
        static constexpr double minimumBpm = 40.0, maximumBpm = 240.0, restartAfterMs = 2000.0;
        static constexpr std::size_t tapsAveraged = 4;

        /** A tap at `ms`: the tempo it sets, none for the first tap of a run. */
        std::optional<double> tap(double ms)
        {
            if (! taps.empty() && (ms - taps.back() >= restartAfterMs || ms <= taps.back()))
                taps.clear();
            taps.push_back(ms);
            while (taps.size() > tapsAveraged)
                taps.pop_front();
            if (taps.size() < 2)
                return std::nullopt;
            const double interval = (taps.back() - taps.front()) / static_cast<double>(taps.size() - 1);
            const double bpm = 60000.0 / interval;
            return bpm < minimumBpm ? minimumBpm : bpm > maximumBpm ? maximumBpm : bpm;
        }

        /** Taps in the run now (0 to 4). */
        [[nodiscard]] std::size_t count() const noexcept { return taps.size(); }
        void reset() noexcept { taps.clear(); }

    private:
        std::deque<double> taps;
    };
}
