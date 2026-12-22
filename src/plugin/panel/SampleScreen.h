#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/panel/PictureEdit.h"
#include "plugin/panel/Rack.h"

namespace coolsynth::synth::v3 { struct LoadedStyle; struct SampleZone; }

/*
    0.35.0 (D667, the drawing sample-screen-2026-12-23): the Sample card's big screen. Its picture is the recording the
    slot plays across the width, both sides in one lane, on a time ruler: Start and End as flags on top, Loop Start and
    Loop End as flags below with the loop tinted and its crossfade's handle, the play line of the note sounding, an
    overview of the whole recording with the part shown as a box to drag. Snap to zero (on by default, a view setting)
    puts a flag on the nearest zero crossing; Fit shows the whole recording. A drag across the wave selects a piece and a
    small bar offers "Set start and end", "Set loop" and "Zoom to selection". A user file's slices are lines with their
    keys. Every flag and handle moves the card's own settings (Start, End, Loop Start, Loop End, Loop Fade), a drag one
    undo step, Ctrl fine; nothing changes the recording. The knobs stand below under their groups' captions (grid()).
*/
namespace coolsynth::panel::sampleScreen
{
    /** The big screen's measures: 1240 by 452 (narrower only where the board is), the picture 268 high at 16, 50. */
    inline constexpr float width = 1240.0f, height = 452.0f, pictureX = 16.0f, pictureY = 50.0f, pictureH = 268.0f;
    inline constexpr float knobY = 388.0f, pitch = 62.0f, knobX = 44.0f, rowPitch = 96.0f;
    [[nodiscard]] inline juce::Rectangle<float> pictureIn(float screenWidth) { return { pictureX, pictureY, screenWidth - 2.0f * pictureX, pictureH }; }

    /** The head line's split for a Sample card: Count and First Key stay knobs (the Slices group), Files leaves (it stays
        on the card's wide state). */
    void splitHeads(std::vector<Place>& heads, std::vector<Place>& places);
    /** The knobs on the drawing's grid: Sample (the chooser, Style); Play (Start, End); Loop (Loop Start, Loop End, Loop
        Fade); Pitch (Octave, Semitone, Fine); Level (Level, Pan); Slices (Slices, Count, Sensitivity, First Key); the rest
        on a second row. Loop and Reverse go to the head line (splitHeads). */
    std::vector<Place> grid(const std::vector<Place>& in, std::vector<juce::Point<float>>& centres, std::vector<Unfolded::Caption>& captions);

    /** The recording a slot plays, as the picture reads it: a generated sample, an instrument's zone for C4 (copied), or
        the user's file (kept). Never written. */
    struct Recording
    {
        int frames = 0;
        double rate = 48000.0;
        int channels = 1;
        bool generated = false;
        const float* bank = nullptr;                          // a generated sample's frames
        std::vector<float> left, right;                       // an instrument's zone, copied while its memory was held
        std::shared_ptr<const coolsynth::synth::v3::LoadedStyle> style; // the user's file, as loaded
        const coolsynth::synth::v3::SampleZone* zone = nullptr;
        static constexpr int block = 64;
        std::vector<float> low, high;                         // each block's lowest and highest, both sides together
        [[nodiscard]] float at(int frame, int channel) const noexcept;
        [[nodiscard]] float mono(int frame) const noexcept { return 0.5f * (at(frame, 0) + at(frame, channels > 1 ? 1 : 0)); }
        void measurePeaks();
        [[nodiscard]] double seconds() const noexcept { return rate > 0.0 ? frames / rate : 0.0; }
    };

    /** The zero crossing nearest `frame` within `within` frames (the frame of the pair nearer zero), else `frame`. */
    [[nodiscard]] int zeroCrossingNear(const Recording&, int frame, int within);

    /** A small button drawn as the panel's (CapButton's look), painting itself: the selection's bar, Snap and Fit. */
    class Cap final : public juce::Component
    {
    public:
        Cap(const kit::Skin&, Repaints&, const juce::String& words, bool isSwitch);
        void paint(juce::Graphics&) override;
        void resized() override;
        void refresh();
        [[nodiscard]] float widthNeeded() const;
        CapButton button;
        bool enabledNow = true;
    };

    class SampleEditor final : public pictureEdit::Editor
    {
    public:
        /** `prefix` "pA.g1."; `userFile` the slot's file's name (empty for none); the parts named under `name` in `map`. */
        SampleEditor(pictureEdit::Context, juce::String prefix, std::function<juce::String()> userFile, Repaints&, UiMap&, juce::String name);
        ~SampleEditor() override;

        bool readValues() override;
        [[nodiscard]] std::vector<pictureEdit::Handle> handles() const override;
        [[nodiscard]] juce::String says() const override;
        juce::String actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice) override;

        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void resized() override;

        /** Snap and Fit, for the head line (children of the big screen, owned here). */
        [[nodiscard]] std::vector<juce::Component*> headParts();
        /** Places Snap and Fit from `x` on the head line; the x after them. */
        float placeHeadParts(float x, float right, float headLine);
        /** The play line: where the newest note plays, 0 to 1 of the recording; -1 none. */
        void showPlace(float place);

        // the view and the selection, 0 to 1 of the recording
        [[nodiscard]] std::pair<double, double> view() const noexcept { return { viewFrom, viewTo }; }
        [[nodiscard]] std::optional<std::pair<double, double>> selection() const noexcept { return selected; }
        [[nodiscard]] bool snaps() const noexcept { return snap; }
        [[nodiscard]] bool barShown() const noexcept { return barOn; }
        [[nodiscard]] const Recording* recording() const noexcept { return shown.get(); }
        /** Tests: waits for a file or an instrument being read, up to `ms`; true when there is a recording. */
        bool waitForRecording(int ms);
        void fit();
        void zoomTo(double from, double to);
        void select(double from, double to);
        void setSnap(bool on);
        void setStartAndEnd();
        void setLoop();
        void zoomToSelection();
        /** Where a place (0 to 1 of the recording) lies across, and back. */
        [[nodiscard]] float xOf(double place) const noexcept;
        [[nodiscard]] double placeAt(float x) const noexcept;

        enum Part { startFlag = 0, endFlag, loopStartFlag, loopEndFlag, fadeHandle };

    protected:
        void paintPicture(juce::Graphics&) override;
        [[nodiscard]] juce::StringArray settingsOf(const pictureEdit::Handle&) const override;
        void dragTo(const pictureEdit::Handle&, juce::Point<float> to) override;
        [[nodiscard]] juce::String readoutOf(const pictureEdit::Handle&) const override;
        void dragEnded() override;
        void doubleClicked(juce::Point<float>, int handle) override;
        bool pressOff(juce::Point<float>, const juce::ModifierKeys&) override;
        void dragOff(juce::Point<float>) override;

    private:
        struct Values
        {
            float start = 0.0f, end = 1.0f, loopStart = 0.0f, loopEnd = 1.0f, fade = 0.2f;
            bool loop = true, reverse = false;
            int sample = 0, style = 0, slices = 0, count = 16, firstKey = 48;
            float sensitivity = 0.5f;
            juce::String file;
            bool operator==(const Values&) const = default;
        };
        struct Pending
        {
            std::atomic<bool> done { false };
            std::shared_ptr<Recording> result;
        };
        [[nodiscard]] juce::String id(const char* field) const { return prefix + field; }
        [[nodiscard]] Values read() const;
        void startReading();
        [[nodiscard]] bool loopShown() const noexcept;
        /** A setting's place (0 to 1, the way it plays) as a place of the recording, and back (a generated sample
            reversed reads from its end). */
        [[nodiscard]] double shownOf(double setting) const noexcept { return mirrored() ? 1.0 - setting : setting; }
        [[nodiscard]] bool mirrored() const noexcept { return values.reverse && shown != nullptr && shown->generated; }
        [[nodiscard]] juce::Rectangle<float> waveArea() const noexcept;
        [[nodiscard]] juce::Rectangle<float> overviewArea() const noexcept;
        [[nodiscard]] juce::Rectangle<float> tagOf(int part) const;
        [[nodiscard]] double snapped(double place) const;
        [[nodiscard]] juce::String timeText(double place) const;
        [[nodiscard]] std::vector<std::pair<double, juce::String>> slicePlaces() const;
        void viewChanged();
        void placeBar();
        void layOutSpots();
        void clampView();
        [[nodiscard]] double frames() const noexcept { return shown != nullptr ? juce::jmax(1, shown->frames) : 1.0; }

        juce::String prefix;
        std::function<juce::String()> userFile;
        Repaints& repaints;
        UiMap& map;
        juce::String name;
        Values values;
        juce::String sourceKey;
        std::shared_ptr<Recording> shown;
        std::shared_ptr<Pending> pending;
        double viewFrom = 0.0, viewTo = 1.0;
        bool snap = true, barOn = false;
        std::optional<std::pair<double, double>> selected;
        double selectFrom = 0.0;
        float playPlace = -1.0f;
        enum class Off { none, select, overview, loopBand };
        Off offKind = Off::none;
        double grabPlace = 0.0, grabFrom = 0.0, grabLoopStart = 0.0, grabLoopEnd = 0.0;
        juce::Point<float> grabOffset;
        bool grabbing = false;
        std::unique_ptr<Cap> setBoth, setLoopButton, zoomButton, snapButton, fitButton;
        std::vector<std::unique_ptr<juce::Component>> spots; // the parts' names: start, end, loop start, loop end, fade, overview, selection
    };
}
