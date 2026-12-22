#include "plugin/panel/SampleScreen.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
#include <thread>

#include "synth/v3/Modulation.h"
#include "synth/v3/SampleGenerator.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/Samples.h"
#include "synth/v3/UserLibrary.h"

namespace coolsynth::panel::sampleScreen
{
    namespace sv3 = coolsynth::synth::v3;
    namespace pe = pictureEdit;

    namespace
    {
        const juce::String dotWords = juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::Colour tagInk { 0xff0d1114 }; // the drawing's dark lettering on a flag

        // the picture's rows, from its top (the drawing's y)
        constexpr float pad = 10.0f, rulerY = 20.0f, flagTop = 23.0f, waveTop = 41.0f, waveFoot = 199.0f, flagFoot = 201.0f, overviewTop = 232.0f,
                        overviewFoot = 262.0f, tagHeight = 16.0f;

        juce::Font tagFont() { return kit::cssFont(kit::Face::labelBold, 10.0f); }
        juce::Font monoFont(float size) { return kit::cssFont(kit::Face::mono, size); }

        const char* partWord(int part)
        {
            switch (part)
            {
                case SampleEditor::startFlag: return "Start";
                case SampleEditor::endFlag: return "End";
                case SampleEditor::loopStartFlag: return "Loop start";
                case SampleEditor::loopEndFlag: return "Loop end";
                default: return "Loop Fade";
            }
        }

        const char* partName(int part)
        {
            switch (part)
            {
                case SampleEditor::startFlag: return "start";
                case SampleEditor::endFlag: return "end";
                case SampleEditor::loopStartFlag: return "loopstart";
                case SampleEditor::loopEndFlag: return "loopend";
                default: return "fade";
            }
        }

        /** The zone the engine plays for a C4 at full velocity (a kit: the file nearest C4), as the card's outline. */
        const sv3::SampleZone* zoneFor(const sv3::LoadedStyle& style)
        {
            if (! style.kit)
                return style.pick(60.0f, 1.0f, 0);
            const sv3::SampleZone* best = nullptr;
            for (const auto& z : style.zones)
                if (best == nullptr || std::abs(z.root - 60) < std::abs(best->root - 60))
                    best = &z;
            return best;
        }

        std::optional<std::pair<float, float>> pairOf(const juce::String& choice)
        {
            juce::StringArray words;
            words.addTokens(choice.replaceCharacter(',', ' '), " ", "");
            words.removeEmptyStrings();
            if (words.size() != 2)
                return std::nullopt;
            return std::pair { words[0].getFloatValue(), words[1].getFloatValue() };
        }
    }

    // ---- The head line's split and the knobs' grid -------------------------------------------------------------------

    void splitHeads(std::vector<Place>& heads, std::vector<Place>& places)
    {
        std::vector<Place> kept;
        for (const auto& h : heads)
        {
            const auto field = h.setting.id.fromLastOccurrenceOf(".", false, false);
            if (field == "files")
                continue; // stays on the card's wide state (the drawing)
            if (h.setting.name == "Count" || h.setting.name == "First Key")
                places.push_back(h);
            else
                kept.push_back(h);
        }
        // Loop and Reverse (the type's own Off and On, held 0 to 1) are switches on the head line, as the drawing's
        std::vector<Place> knobs;
        std::vector<Place> switches;
        for (const auto& p : places)
            (p.setting.name == "Loop" || p.setting.name == "Reverse" ? switches : knobs).push_back(p);
        switches.insert(switches.end(), kept.begin(), kept.end());
        heads = std::move(switches);
        places = std::move(knobs);
    }

    std::vector<Place> grid(const std::vector<Place>& in, std::vector<juce::Point<float>>& centres, std::vector<Unfolded::Caption>& captions)
    {
        struct Slot
        {
            const char* name;
            float column;
            const char* group;
        };
        // half a column between the groups, as the drawing spaces them
        static const std::vector<Slot> table { { "Sample", 0.0f, "Sample" }, { "Style", 1.0f, nullptr },
                                               { "Start", 2.5f, "Play" }, { "End", 3.5f, nullptr },
                                               { "Loop Start", 5.0f, "Loop" }, { "Loop End", 6.0f, nullptr }, { "Loop Fade", 7.0f, nullptr },
                                               { "Octave", 8.5f, "Pitch" }, { "Semitone", 9.5f, nullptr }, { "Fine", 10.5f, nullptr },
                                               { "Level", 12.0f, "Level" }, { "Pan", 13.0f, nullptr },
                                               { "Slices", 14.5f, "Slices" }, { "Count", 15.5f, nullptr }, { "Sensitivity", 16.5f, nullptr }, { "First Key", 17.5f, nullptr } };
        struct At
        {
            int row;
            float column;
            Place place;
            juce::String group;
        };
        std::vector<At> placed;
        std::set<const Slot*> taken;
        std::vector<Place> rest;
        for (const auto& p : in)
        {
            const auto it = std::find_if(table.begin(), table.end(), [&p, &taken](const Slot& s) { return p.setting.name == s.name && taken.count(&s) == 0; });
            if (it == table.end())
            {
                rest.push_back(p);
                continue;
            }
            taken.insert(&*it);
            // its group: the nearest name at or before it in the table
            juce::String group;
            for (auto back = it;; --back)
            {
                if (back->group != nullptr)
                {
                    group = back->group;
                    break;
                }
                if (back == table.begin())
                    break;
            }
            placed.push_back({ 0, it->column, p, group });
        }
        // the rest (a second or third slot's Amount): on a second row
        float column = 0.0f;
        int row = 1;
        constexpr float most = 17.0f; // the board leaves the screen 1206 wide: the last dial's middle at 1129
        for (const auto& p : rest)
        {
            if (column > most)
            {
                column = 0.0f;
                ++row;
            }
            placed.push_back({ row, column, p, juce::String("More") });
            column += 1.0f;
        }
        std::sort(placed.begin(), placed.end(), [](const At& a, const At& b) { return a.row != b.row ? a.row < b.row : a.column < b.column; });
        // each group's caption over its first knob placed, across to its last on the row
        for (std::size_t i = placed.size(); i-- > 1;)
            if (placed[i].group == placed[i - 1].group && placed[i].row == placed[i - 1].row)
                placed[i].group.clear();
        const auto centreOf = [](int r, float c) { return juce::Point<float>(knobX + pitch * c, knobY + rowPitch * static_cast<float>(r)); };
        std::vector<Place> out;
        centres.clear();
        captions.clear();
        for (std::size_t i = 0; i < placed.size(); ++i)
        {
            out.push_back(placed[i].place);
            centres.push_back(centreOf(placed[i].row, placed[i].column));
            if (placed[i].group.isEmpty())
                continue;
            std::size_t last = i;
            while (last + 1 < placed.size() && placed[last + 1].row == placed[i].row && placed[last + 1].group.isEmpty())
                ++last;
            const auto a = centreOf(placed[i].row, placed[i].column), b = centreOf(placed[last].row, placed[last].column);
            const float left = a.x - pitch * 0.5f + 4.0f;
            captions.push_back({ placed[i].group, { left, a.y - 22.0f - 14.0f, b.x + pitch * 0.5f - left, 12.0f } });
        }
        return out;
    }

    // ---- The recording --------------------------------------------------------------------------------------------------

    float Recording::at(int frame, int channel) const noexcept
    {
        if (frame < 0 || frame >= frames)
            return 0.0f;
        if (bank != nullptr)
            return bank[frame];
        if (zone != nullptr)
            return zone->at(frame, channels > 1 ? channel : 0);
        const auto& side = channel > 0 && ! right.empty() ? right : left;
        return static_cast<std::size_t>(frame) < side.size() ? side[static_cast<std::size_t>(frame)] : 0.0f;
    }

    void Recording::measurePeaks()
    {
        const int blocks = (frames + block - 1) / block;
        low.assign(static_cast<std::size_t>(blocks), 0.0f);
        high.assign(static_cast<std::size_t>(blocks), 0.0f);
        for (int b = 0; b < blocks; ++b)
        {
            float lo = 0.0f, hi = 0.0f;
            bool any = false;
            for (int f = b * block; f < std::min(frames, (b + 1) * block); ++f)
                for (int c = 0; c < std::max(1, std::min(2, channels)); ++c)
                {
                    const float v = at(f, c);
                    lo = any ? std::min(lo, v) : v;
                    hi = any ? std::max(hi, v) : v;
                    any = true;
                }
            low[static_cast<std::size_t>(b)] = lo;
            high[static_cast<std::size_t>(b)] = hi;
        }
    }

    int zeroCrossingNear(const Recording& r, int frame, int within)
    {
        if (r.frames < 2)
            return frame;
        frame = juce::jlimit(0, r.frames - 1, frame);
        // outward from the frame: the first pair whose signs differ, its frame nearer zero
        for (int d = 0; d <= within; ++d)
            for (const int f : { frame - d, frame + d })
            {
                if (f < 0 || f + 1 >= r.frames)
                    continue;
                const float a = r.mono(f), b = r.mono(f + 1);
                if (a == 0.0f)
                    return f;
                if ((a < 0.0f) != (b < 0.0f))
                    return std::abs(a) <= std::abs(b) ? f : f + 1;
            }
        return frame;
    }

    // ---- A small button ---------------------------------------------------------------------------------------------------

    Cap::Cap(const kit::Skin& s, Repaints& r, const juce::String& words, bool isSwitch) : button(s, r, words, false)
    {
        button.small = true;
        if (isSwitch)
        {
            button.switchDot = true;
            button.kind = CapButton::Kind::toggle;
        }
        addAndMakeVisible(button);
        setPaintingIsUnclipped(false);
    }

    void Cap::resized() { button.setBounds(getLocalBounds()); }

    void Cap::paint(juce::Graphics& g)
    {
        if (! enabledNow)
            g.beginTransparencyLayer(0.4f);
        button.paintStill(g, getLocalBounds().toFloat());
        if (! enabledNow)
            g.endTransparencyLayer();
    }

    void Cap::refresh()
    {
        if (button.refresh())
            repaint();
    }

    float Cap::widthNeeded() const { return button.switchDot ? CapButton::switchWidth(button.text()) : CapButton::plainWidth(button.text()); }

    // ---- The editor ---------------------------------------------------------------------------------------------------------

    SampleEditor::SampleEditor(pe::Context c, juce::String idPrefix, std::function<juce::String()> file, Repaints& r, UiMap& m, juce::String mapName)
        : Editor(std::move(c), true), prefix(std::move(idPrefix)), userFile(std::move(file)), repaints(r), map(m), name(std::move(mapName))
    {
        setTitle("Sample picture");
        setHelpText(context.where + dotWords + "drag a flag: Start, End, the loop (Snap to zero puts it on a zero crossing); drag across the wave: a "
                    "selection; the wheel zooms, Shift scrolls; Ctrl: fine; double-click a flag: its default");
        const auto& skin = context.skin();
        const auto make = [&](std::unique_ptr<Cap>& cap, const char* words, bool isSwitch, std::function<void()> act, const juce::String& help)
        {
            cap = std::make_unique<Cap>(skin, repaints, words, isSwitch);
            cap->button.onClick = std::move(act);
            cap->button.setHelpText(context.where + dotWords + help);
        };
        make(setBoth, "Set start and end", false, [this] { setStartAndEnd(); }, "Set start and end: Start and End to the selection's ends");
        make(setLoopButton, "Set loop", false, [this] { setLoop(); }, "Set loop: Loop Start and Loop End to the selection's ends; Loop turns on");
        make(zoomButton, "Zoom to selection", false, [this] { zoomToSelection(); }, "Zoom to selection: the view to the selection");
        make(snapButton, "Snap to zero", true, [this] { setSnap(! snap); }, "Snap to zero: a flag dragged lands on the nearest zero crossing (a view setting)");
        make(fitButton, "Fit", false, [this] { fit(); }, "Fit: the whole recording in view");
        snapButton->button.lit = [this] { return snap; };
        snapButton->refresh();
        for (auto* cap : { setBoth.get(), setLoopButton.get(), zoomButton.get() })
            addChildComponent(*cap);
        for (int i = 0; i < 7; ++i)
        {
            auto spot = std::make_unique<juce::Component>();
            spot->setInterceptsMouseClicks(false, false);
            addAndMakeVisible(*spot);
            spots.push_back(std::move(spot));
        }
        const auto partSays = [this](int part)
        {
            return [this, part]
            {
                const auto hs = handles();
                const bool on = std::any_of(hs.begin(), hs.end(), [part](const pe::Handle& h) { return h.index == part; });
                if (! on)
                    return juce::String(partWord(part)) + ": not shown (" + (part == fadeHandle || part >= loopStartFlag ? "Loop is off, or the recording plays its own loop" : "no recording") + ")";
                if (part == fadeHandle)
                    return "handle, Loop Fade " + textOf(id("p6")) + " (dragged sideways)";
                const char* field = part == startFlag ? "p2" : part == endFlag ? "end" : part == loopStartFlag ? "p4" : "p5";
                return "flag, " + juce::String(partWord(part)) + " at " + timeText(shownOf(valueOf(id(field)))) + " (" + textOf(id(field)) + "; a value 0 to 1 of the recording drags it)";
            };
        };
        for (int part = startFlag; part <= fadeHandle; ++part)
            map.add(name + "." + partName(part), *spots[static_cast<std::size_t>(part)], partSays(part));
        map.add(name + ".overview", *spots[5], [this]
        {
            return "overview, the whole recording, the part shown " + timeText(viewFrom) + " to " + timeText(viewTo) + " as a box (a value 0 to 1 centres it; drag the box, double-click: Fit)";
        });
        map.add(name + ".selection", *spots[6], [this]
        {
            return selected.has_value() ? "selection, " + timeText(selected->first) + " to " + timeText(selected->second) : juce::String("no selection (a choice 'from to', 0 to 1 of the recording, selects)");
        });
        map.add(name + ".setstartend", *setBoth, [this] { return "button, Set start and end" + juce::String(barOn ? "" : " (shown with a selection)"); });
        map.add(name + ".setloop", *setLoopButton, [this] { return "button, Set loop" + juce::String(barOn ? (setLoopButton->enabledNow ? "" : " (dim: the recording plays its own loop)") : " (shown with a selection)"); });
        map.add(name + ".zoom", *zoomButton, [this] { return "button, Zoom to selection" + juce::String(barOn ? "" : " (shown with a selection)"); });
        map.add(name + ".snap", *snapButton, [this] { return juce::String("switch, Snap to zero: ") + (snap ? "on" : "off"); });
        map.add(name + ".fit", *fitButton, [] { return juce::String("button, Fit: the whole recording in view"); });
    }

    SampleEditor::~SampleEditor()
    {
        for (auto& s : spots)
            map.remove(*s);
        for (auto* cap : { setBoth.get(), setLoopButton.get(), zoomButton.get(), snapButton.get(), fitButton.get() })
            map.remove(*cap);
    }

    std::vector<juce::Component*> SampleEditor::headParts() { return { snapButton.get(), fitButton.get() }; }

    float SampleEditor::placeHeadParts(float x, float right, float headLine)
    {
        for (auto* cap : { snapButton.get(), fitButton.get() })
        {
            const float w = cap->widthNeeded();
            const bool fits = x + w <= right;
            cap->setVisible(fits);
            if (fits)
                cap->setBounds(juce::Rectangle<float>(x, headLine * 0.5f - 11.0f, w, 22.0f).getSmallestIntegerContainer());
            x += fits ? w + 6.0f : 0.0f;
        }
        return x;
    }

    SampleEditor::Values SampleEditor::read() const
    {
        // the slot's settings in the type's units, as the engine reads them (the generic settings hold 0 to 1)
        const auto& d = sv3::SampleGenerator::descriptor();
        const auto units = [this, &d](int param)
        {
            auto* p = context.parameter ? context.parameter(id(("p" + juce::String(param + 1)).toRawUTF8())) : nullptr;
            return p != nullptr ? sv3::descriptorToUnits(d.params[static_cast<std::size_t>(param)], p->getValue()) : d.params[static_cast<std::size_t>(param)].def;
        };
        using P = sv3::SampleGenerator::Param;
        Values v;
        v.start = units(P::start);
        v.end = valueOf(id("end"));
        v.loop = units(P::loop) >= 0.5f;
        v.loopStart = units(P::loopStart);
        v.loopEnd = units(P::loopEnd);
        v.fade = units(P::fade);
        v.reverse = units(P::reverse) >= 0.5f;
        v.sample = juce::roundToInt(units(P::sample));
        v.style = juce::roundToInt(units(P::style));
        v.slices = juce::roundToInt(units(P::slices));
        v.count = juce::roundToInt(units(P::count)) + sv3::SampleGenerator::fewestSlices;
        v.sensitivity = units(P::sense);
        v.firstKey = juce::roundToInt(units(P::firstKey));
        v.file = userFile ? userFile() : juce::String();
        return v;
    }

    void SampleEditor::startReading()
    {
        pending.reset();
        if (values.file.isNotEmpty())
        {
            auto job = std::make_shared<Pending>();
            pending = job;
            std::thread([job, file = sv3::UserLibrary::instance().fileFor(values.file)]
            {
                auto loaded = sv3::UserLibrary::load(file);
                if (loaded.sample != nullptr)
                {
                    auto r = std::make_shared<Recording>();
                    std::shared_ptr<const sv3::LoadedStyle> style(std::move(loaded.sample));
                    if (const auto* z = zoneFor(*style); z != nullptr && z->frames > 0)
                    {
                        r->style = style;
                        r->zone = z;
                        r->frames = z->frames;
                        r->rate = z->rate;
                        r->channels = z->channels;
                        r->measurePeaks();
                        job->result = r;
                    }
                }
                job->done = true;
            }).detach();
            return;
        }
        if (values.sample >= sv3::SampleBank::sampleCount)
        {
            auto job = std::make_shared<Pending>();
            pending = job;
            std::thread([job, instrument = values.sample - sv3::SampleBank::sampleCount, style = values.style]
            {
                auto& library = sv3::SampleLibrary::instance();
                for (int tries = 0; tries < 200 && library.installed(instrument, style); ++tries)
                {
                    {
                        // its memory is not reused while this scope stands; the zone copied out
                        const sv3::SampleLibrary::ReadScope scope;
                        if (const auto* loaded = library.request(instrument, style))
                        {
                            if (const auto* z = zoneFor(*loaded); z != nullptr && z->frames > 0)
                            {
                                auto r = std::make_shared<Recording>();
                                r->frames = z->frames;
                                r->rate = z->rate;
                                r->channels = z->channels;
                                r->left.resize(static_cast<std::size_t>(z->frames));
                                if (z->channels > 1)
                                    r->right.resize(static_cast<std::size_t>(z->frames));
                                for (int f = 0; f < z->frames; ++f)
                                {
                                    r->left[static_cast<std::size_t>(f)] = z->at(f, 0);
                                    if (z->channels > 1)
                                        r->right[static_cast<std::size_t>(f)] = z->at(f, 1);
                                }
                                r->measurePeaks();
                                job->result = r;
                            }
                            break;
                        }
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
                job->done = true;
            }).detach();
            return;
        }
        auto r = std::make_shared<Recording>();
        r->generated = true;
        r->bank = sv3::SampleBank::instance().data(juce::jlimit(0, sv3::SampleBank::sampleCount - 1, values.sample), 0);
        r->frames = sv3::SampleBank::length;
        r->rate = sv3::SampleBank::sourceRate;
        r->channels = 1;
        r->measurePeaks();
        shown = r;
    }

    bool SampleEditor::readValues()
    {
        bool changedNow = false;
        const auto now = read();
        const auto key = now.file.isNotEmpty() ? "file:" + now.file
                         : now.sample >= sv3::SampleBank::sampleCount ? "style:" + juce::String(now.sample) + ":" + juce::String(now.style)
                                                                      : "made:" + juce::String(now.sample);
        if (! (now == values))
        {
            values = now;
            changedNow = true;
        }
        if (key != sourceKey)
        {
            sourceKey = key;
            shown.reset();
            selected.reset();
            barOn = false;
            viewFrom = 0.0;
            viewTo = 1.0;
            startReading();
            changedNow = true;
        }
        if (pending != nullptr && pending->done)
        {
            shown = pending->result;
            pending.reset();
            changedNow = true;
        }
        if (changedNow)
        {
            setLoopButton->enabledNow = shown == nullptr || shown->generated;
            placeBar();
            layOutSpots();
            repaint();
        }
        snapButton->refresh();
        return changedNow;
    }

    bool SampleEditor::waitForRecording(int ms)
    {
        const auto until = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(ms);
        while (pending != nullptr && ! pending->done && juce::Time::getMillisecondCounter() < until)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        (void) readValues();
        return shown != nullptr;
    }

    void SampleEditor::showPlace(float place)
    {
        if (std::abs(place - playPlace) < 1.0e-5f)
            return;
        playPlace = place;
        repaint(waveArea().expanded(2.0f).toNearestInt());
    }

    juce::Rectangle<float> SampleEditor::waveArea() const noexcept
    {
        return { area.getX() + pad, area.getY() + waveTop, area.getWidth() - 2.0f * pad, waveFoot - waveTop };
    }

    juce::Rectangle<float> SampleEditor::overviewArea() const noexcept
    {
        return { area.getX() + pad, area.getY() + overviewTop, area.getWidth() - 2.0f * pad, overviewFoot - overviewTop };
    }

    float SampleEditor::xOf(double place) const noexcept
    {
        const auto w = waveArea();
        const double span = std::max(1.0e-9, viewTo - viewFrom);
        return w.getX() + static_cast<float>((place - viewFrom) / span * w.getWidth());
    }

    double SampleEditor::placeAt(float x) const noexcept
    {
        const auto w = waveArea();
        return viewFrom + (viewTo - viewFrom) * static_cast<double>((x - w.getX()) / std::max(1.0f, w.getWidth()));
    }

    bool SampleEditor::loopShown() const noexcept { return values.loop && shown != nullptr && shown->generated; }

    double SampleEditor::snapped(double place) const
    {
        if (! snap || shown == nullptr)
            return place;
        // within 8 pixels' worth of frames, at least 64
        const double framesPerPixel = (viewTo - viewFrom) * frames() / std::max(1.0f, waveArea().getWidth());
        const int within = std::max(64, static_cast<int>(std::ceil(8.0 * framesPerPixel)));
        const int f = zeroCrossingNear(*shown, static_cast<int>(std::lround(place * frames())), within);
        return f / frames();
    }

    juce::String SampleEditor::timeText(double place) const
    {
        const double s = shown != nullptr ? place * shown->seconds() : 0.0;
        return juce::String(s, s < 10.0 ? 2 : 1) + " s";
    }

    std::vector<pe::Handle> SampleEditor::handles() const
    {
        std::vector<pe::Handle> out;
        if (shown == nullptr)
            return out;
        const auto add = [&out](int part, juce::Point<float> at)
        {
            pe::Handle h;
            h.kind = pe::Handle::Kind::point;
            h.index = part;
            h.at = at;
            out.push_back(h);
        };
        add(startFlag, { xOf(shownOf(values.start)), area.getY() + flagTop + tagHeight * 0.5f });
        add(endFlag, { xOf(shownOf(values.end)), area.getY() + flagTop + tagHeight * 0.5f });
        if (loopShown())
        {
            add(loopStartFlag, { xOf(shownOf(values.loopStart)), area.getY() + flagFoot + tagHeight * 0.5f });
            add(loopEndFlag, { xOf(shownOf(values.loopEnd)), area.getY() + flagFoot + tagHeight * 0.5f });
            const double fadeAt = values.loopEnd - 0.5 * (values.loopEnd - values.loopStart) * values.fade; // the engine's law
            add(fadeHandle, { xOf(shownOf(fadeAt)), area.getY() + waveFoot - 4.0f - 44.0f });
        }
        return out;
    }

    juce::Rectangle<float> SampleEditor::tagOf(int part) const
    {
        const auto hs = handles();
        const auto it = std::find_if(hs.begin(), hs.end(), [part](const pe::Handle& h) { return h.index == part; });
        if (it == hs.end())
            return {};
        if (part == fadeHandle)
            return juce::Rectangle<float>(12.0f, 12.0f).withCentre(it->at);
        const float w = std::ceil(widthOf(tagFont(), partWord(part))) + 12.0f;
        const float y = part <= endFlag ? area.getY() + flagTop : area.getY() + flagFoot;
        // Start's and Loop start's tags right of their lines, End's and Loop end's left; turned where the edge is near
        bool right = part == startFlag || part == loopStartFlag;
        const auto wave = waveArea();
        if (right && it->at.x + w > wave.getRight() + pad)
            right = false;
        else if (! right && it->at.x - w < wave.getX() - pad)
            right = true;
        return { right ? it->at.x : it->at.x - w, y, w, tagHeight };
    }

    juce::StringArray SampleEditor::settingsOf(const pe::Handle& h) const
    {
        switch (h.index)
        {
            case startFlag: return { id("p2") };
            case endFlag: return { id("end") };
            case loopStartFlag: return { id("p4") };
            case loopEndFlag: return { id("p5") };
            default: return { id("p6") };
        }
    }

    void SampleEditor::dragTo(const pe::Handle& h, juce::Point<float> to)
    {
        if (shown == nullptr)
            return;
        const auto wave = waveArea();
        const double place = juce::jlimit(0.0, 1.0, placeAt(juce::jlimit(wave.getX(), wave.getRight(), to.x)));
        const double least = std::max(2.0 / frames(), 1.0e-4);
        const double shortestLoop = 64.0 / frames(); // the engine's shortest loop is a few frames; the flags never cross
        if (h.index == fadeHandle)
        {
            const double setting = shownOf(place);
            const double half = 0.5 * (values.loopEnd - values.loopStart);
            touch(id("p6"), half > 0.0 ? static_cast<float>(juce::jlimit(0.0, 1.0, (values.loopEnd - setting) / half)) : 0.0f);
        }
        else
        {
            const double setting = shownOf(snapped(place));
            switch (h.index)
            {
                case startFlag: touch(id("p2"), static_cast<float>(juce::jlimit(0.0, std::max(0.0, values.end - least), setting))); break;
                case endFlag: touch(id("end"), static_cast<float>(juce::jlimit(std::min(1.0, values.start + least), 1.0, setting))); break;
                case loopStartFlag: touch(id("p4"), static_cast<float>(juce::jlimit(0.0, std::max(0.0, values.loopEnd - shortestLoop), setting))); break;
                case loopEndFlag: touch(id("p5"), static_cast<float>(juce::jlimit(std::min(1.0, values.loopStart + shortestLoop), 1.0, setting))); break;
                default: break;
            }
        }
        values = read();
        layOutSpots();
        repaint();
    }

    juce::String SampleEditor::readoutOf(const pe::Handle& h) const
    {
        if (h.index == fadeHandle)
            return "Loop Fade " + textOf(id("p6"));
        const char* field = h.index == startFlag ? "p2" : h.index == endFlag ? "end" : h.index == loopStartFlag ? "p4" : "p5";
        return juce::String(partWord(h.index)) + " " + timeText(shownOf(valueOf(id(field)))) + dotWords + textOf(id(field));
    }

    void SampleEditor::dragEnded()
    {
        if (offKind == Off::select && selected.has_value())
        {
            if (std::abs(xOf(selected->second) - xOf(selected->first)) > 2.0f)
                barOn = true;
            else
                selected.reset();
        }
        offKind = Off::none;
        placeBar();
        layOutSpots();
        repaint();
    }

    void SampleEditor::doubleClicked(juce::Point<float> at, int)
    {
        if (overviewArea().contains(at))
        {
            fit();
            return;
        }
        const auto hs = handles();
        for (const auto& h : hs)
            if (tagOf(h.index).expanded(2.0f).contains(at) || (h.index != fadeHandle && std::abs(at.x - h.at.x) <= 4.0f && waveArea().contains(at)))
            {
                const auto ids = settingsOf(h);
                if (auto* p = context.parameter ? context.parameter(ids[0]) : nullptr)
                    touch(ids[0], p->convertFrom0to1(p->getDefaultValue()));
                endTouches();
                values = read();
                layOutSpots();
                repaint();
                return;
            }
    }

    bool SampleEditor::pressOff(juce::Point<float> at, const juce::ModifierKeys&)
    {
        if (shown == nullptr)
            return false;
        const auto overview = overviewArea();
        if (overview.expanded(0.0f, 2.0f).contains(at))
        {
            const double place = juce::jlimit(0.0, 1.0, static_cast<double>((at.x - overview.getX()) / overview.getWidth()));
            if (place < viewFrom || place > viewTo) // off the box: the view centred there, then dragged
            {
                const double span = viewTo - viewFrom;
                viewFrom = place - 0.5 * span;
                viewTo = viewFrom + span;
                viewChanged();
            }
            offKind = Off::overview;
            grabPlace = place;
            grabFrom = viewFrom;
            return true;
        }
        if (loopShown())
        {
            const float a = xOf(shownOf(values.loopStart)), b = xOf(shownOf(values.loopEnd));
            const float y0 = area.getY() + flagFoot, y1 = y0 + tagHeight;
            if (at.y >= y0 - 2.0f && at.y <= y1 && at.x > std::min(a, b) && at.x < std::max(a, b))
            {
                offKind = Off::loopBand;
                grabPlace = placeAt(at.x);
                grabLoopStart = values.loopStart;
                grabLoopEnd = values.loopEnd;
                return true;
            }
        }
        if (waveArea().contains(at))
        {
            offKind = Off::select;
            selectFrom = juce::jlimit(0.0, 1.0, placeAt(at.x));
            selected = std::pair { selectFrom, selectFrom };
            barOn = false;
            placeBar();
            repaint();
            return true;
        }
        return false;
    }

    void SampleEditor::dragOff(juce::Point<float> at)
    {
        switch (offKind)
        {
            case Off::overview:
            {
                const auto overview = overviewArea();
                const double place = static_cast<double>((at.x - overview.getX()) / overview.getWidth());
                const double span = viewTo - viewFrom;
                viewFrom = grabFrom + (place - grabPlace);
                viewTo = viewFrom + span;
                viewChanged();
                break;
            }
            case Off::loopBand:
            {
                // the loop moved whole, its length kept; its start on a zero crossing with Snap
                const double length = grabLoopEnd - grabLoopStart;
                double d = placeAt(at.x) - grabPlace;
                if (mirrored())
                    d = -d;
                double from = juce::jlimit(0.0, 1.0 - length, grabLoopStart + d);
                from = juce::jlimit(0.0, 1.0 - length, shownOf(snapped(shownOf(from))));
                touch(id("p4"), static_cast<float>(from));
                touch(id("p5"), static_cast<float>(from + length));
                values = read();
                layOutSpots();
                repaint();
                break;
            }
            case Off::select:
            {
                const double place = juce::jlimit(0.0, 1.0, placeAt(at.x));
                selected = std::pair { std::min(selectFrom, place), std::max(selectFrom, place) };
                layOutSpots();
                repaint();
                break;
            }
            case Off::none: break;
        }
    }

    void SampleEditor::mouseDown(const juce::MouseEvent& e)
    {
        grabbing = false;
        // a flag is taken by its tag or its line, the fade handle by its dot: the press handed on at the handle's place,
        // so the line keeps its distance from the pointer through the drag
        if (! e.mods.isPopupMenu())
        {
            const auto hs = handles();
            for (auto i = hs.size(); i-- > 0;)
            {
                const auto& h = hs[i];
                const bool onLine = h.index != fadeHandle && std::abs(e.position.x - h.at.x) <= 4.0f
                                    && e.position.y >= area.getY() + (h.index <= endFlag ? flagTop : waveTop)
                                    && e.position.y <= area.getY() + (h.index <= endFlag ? waveFoot : flagFoot + tagHeight);
                if (tagOf(h.index).expanded(1.0f).contains(e.position) || onLine)
                {
                    grabbing = true;
                    grabOffset = h.at - e.position;
                    if (selected.has_value())
                    {
                        selected.reset();
                        barOn = false;
                        placeBar();
                    }
                    Editor::mouseDown(e.withNewPosition(h.at));
                    return;
                }
            }
        }
        if (selected.has_value() && ! waveArea().contains(e.position)) // a click elsewhere drops the selection
        {
            selected.reset();
            barOn = false;
            placeBar();
            layOutSpots();
            repaint();
        }
        Editor::mouseDown(e);
    }

    void SampleEditor::mouseDrag(const juce::MouseEvent& e)
    {
        Editor::mouseDrag(grabbing ? e.withNewPosition(e.position + grabOffset) : e);
    }

    void SampleEditor::mouseUp(const juce::MouseEvent& e)
    {
        Editor::mouseUp(grabbing ? e.withNewPosition(e.position + grabOffset) : e);
        grabbing = false;
    }

    void SampleEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        if (shown == nullptr || ! (waveArea().contains(e.position) || overviewArea().contains(e.position)))
            return;
        const double span = viewTo - viewFrom;
        if (e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY))
        {
            // Shift (or a sideways wheel): scrolled, a notch an eighth of the view
            const float d = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
            viewFrom -= span * static_cast<double>(d) * 0.5;
            viewTo = viewFrom + span;
        }
        else
        {
            // zoomed round the place under the pointer (over the overview: round the box's middle)
            const double around = waveArea().contains(e.position) ? placeAt(e.position.x) : 0.5 * (viewFrom + viewTo);
            const double factor = std::pow(2.0, -static_cast<double>(wheel.deltaY) * 2.0);
            viewFrom = around - (around - viewFrom) * factor;
            viewTo = around + (viewTo - around) * factor;
        }
        viewChanged();
    }

    void SampleEditor::clampView()
    {
        const double least = std::min(1.0, std::max(1.0e-6, 32.0 / frames()));
        double span = juce::jlimit(least, 1.0, viewTo - viewFrom);
        if (! std::isfinite(span))
            span = 1.0;
        viewFrom = juce::jlimit(0.0, 1.0 - span, viewFrom);
        viewTo = viewFrom + span;
    }

    void SampleEditor::viewChanged()
    {
        clampView();
        placeBar();
        layOutSpots();
        repaint();
    }

    void SampleEditor::fit()
    {
        viewFrom = 0.0;
        viewTo = 1.0;
        viewChanged();
    }

    void SampleEditor::zoomTo(double from, double to)
    {
        viewFrom = std::min(from, to);
        viewTo = std::max(from, to);
        viewChanged();
    }

    void SampleEditor::select(double from, double to)
    {
        from = juce::jlimit(0.0, 1.0, from);
        to = juce::jlimit(0.0, 1.0, to);
        selected = std::pair { std::min(from, to), std::max(from, to) };
        barOn = shown != nullptr && selected->second > selected->first;
        placeBar();
        layOutSpots();
        repaint();
    }

    void SampleEditor::setSnap(bool on)
    {
        snap = on;
        snapButton->refresh();
        snapButton->repaint();
    }

    void SampleEditor::setStartAndEnd()
    {
        if (! selected.has_value() || shown == nullptr)
            return;
        // the selection's ends, each on a zero crossing with Snap; one undo step
        const double a = shownOf(snapped(selected->first)), b = shownOf(snapped(selected->second));
        touch(id("p2"), static_cast<float>(std::min(a, b)));
        touch(id("end"), static_cast<float>(std::max(a, b)));
        endTouches();
        values = read();
        layOutSpots();
        repaint();
    }

    void SampleEditor::setLoop()
    {
        if (! selected.has_value() || shown == nullptr || ! setLoopButton->enabledNow)
            return;
        const double a = shownOf(snapped(selected->first)), b = shownOf(snapped(selected->second));
        touch(id("p4"), static_cast<float>(std::min(a, b)));
        touch(id("p5"), static_cast<float>(std::max(a, b)));
        touch(id("p3"), 1.0f);
        endTouches();
        values = read();
        layOutSpots();
        repaint();
    }

    void SampleEditor::zoomToSelection()
    {
        if (selected.has_value() && selected->second > selected->first)
            zoomTo(selected->first, selected->second);
    }

    void SampleEditor::placeBar()
    {
        const bool on = barOn && selected.has_value() && shown != nullptr;
        for (auto* cap : { setBoth.get(), setLoopButton.get(), zoomButton.get() })
            cap->setVisible(on);
        if (! on)
            return;
        // over the selection's left, 6 under the wave's top, kept inside the wave
        const auto wave = waveArea();
        float w = 0.0f;
        for (auto* cap : { setBoth.get(), setLoopButton.get(), zoomButton.get() })
            w += cap->widthNeeded() + 4.0f;
        w -= 4.0f;
        float x = juce::jlimit(wave.getX() + 2.0f, std::max(wave.getX() + 2.0f, wave.getRight() - 2.0f - w), xOf(selected->first));
        for (auto* cap : { setBoth.get(), setLoopButton.get(), zoomButton.get() })
        {
            const float cw = cap->widthNeeded();
            cap->setBounds(juce::Rectangle<float>(x, wave.getY() + 6.0f, cw, 20.0f).getSmallestIntegerContainer());
            x += cw + 4.0f;
        }
    }

    void SampleEditor::layOutSpots()
    {
        for (int part = startFlag; part <= fadeHandle; ++part)
            spots[static_cast<std::size_t>(part)]->setBounds(tagOf(part).getSmallestIntegerContainer());
        spots[5]->setBounds(overviewArea().getSmallestIntegerContainer());
        if (selected.has_value())
        {
            const auto wave = waveArea();
            const float a = juce::jlimit(wave.getX(), wave.getRight(), xOf(selected->first)), b = juce::jlimit(wave.getX(), wave.getRight(), xOf(selected->second));
            spots[6]->setBounds(juce::Rectangle<float>(a, wave.getY(), std::max(1.0f, b - a), wave.getHeight()).getSmallestIntegerContainer());
        }
        else
            spots[6]->setBounds({});
    }

    void SampleEditor::resized()
    {
        placeBar();
        layOutSpots();
    }

    std::vector<std::pair<double, juce::String>> SampleEditor::slicePlaces() const
    {
        std::vector<std::pair<double, juce::String>> out;
        if (shown == nullptr || shown->style == nullptr || shown->style->kit || shown->style->zones.empty() || values.slices <= 0)
            return out;
        const auto& zone = shown->style->zones.front();
        for (int i = 0; values.firstKey + i <= 127; ++i)
        {
            int from = 0, to = 0;
            if (! sv3::SampleGenerator::sliceRange(*shown->style, zone, values.slices, values.count, values.sensitivity, i, from, to))
                break;
            out.emplace_back(from / frames(), juce::MidiMessage::getMidiNoteName(values.firstKey + i, true, true, 4)); // middle C is C4, as the keys row
        }
        return out;
    }

    void SampleEditor::paintPicture(juce::Graphics& g)
    {
        const auto& skin = context.skin();
        const auto& p = skin.colours;
        kit::drawScreen(g, skin, area);
        juce::Graphics::ScopedSaveState keep(g);
        g.reduceClipRegion(area.reduced(1.0f).toNearestInt());
        const auto ink = p.screenInk, hue = p.source;
        const auto wave = waveArea();
        const float yc = wave.getCentreY(), half = wave.getHeight() * 0.5f - 4.0f;
        if (shown == nullptr)
        {
            letter(g, monoFont(11.0f), ink.withAlpha(0.6f), pending != nullptr ? "Reading the recording" : "No recording", wave.getX(), yc, wave.getWidth(),
                   juce::Justification::centred);
            return;
        }
        const auto& r = *shown;
        const double seconds = r.seconds(), span = viewTo - viewFrom;
        // the ruler: a word every step (1, 2 or 5 a power of ten, about eight across), a tick every fifth of it
        {
            const double t0 = viewFrom * seconds, t1 = viewTo * seconds;
            const double step = pe::rulerStep(t1 - t0);
            const double tick = step / 5.0;
            const int decimals = step >= 1.0 ? 0 : step >= 0.1 ? 1 : step >= 0.01 ? 2 : 3;
            g.setFont(monoFont(9.0f));
            for (double t = std::ceil(t0 / tick - 1.0e-6) * tick; t <= t1 + 1.0e-9; t += tick)
            {
                const bool word = std::abs(t / step - std::round(t / step)) < 1.0e-6;
                const float x = xOf(t / seconds);
                g.setColour(ink.withAlpha(0.45f));
                g.fillRect(x - 0.5f, area.getY() + rulerY - (word ? 6.0f : 3.0f), 1.0f, word ? 6.0f : 3.0f);
                if (word)
                {
                    const auto words = juce::String(std::abs(t) < 0.5 * tick ? 0.0 : t, decimals) + " s"; // never "-0.0 s"
                    const float w = widthOf(monoFont(9.0f), words);
                    const float left = juce::jlimit(wave.getX(), wave.getRight() - w, x - w * 0.5f);
                    letterOnBaseline(g, monoFont(9.0f), ink.withAlpha(0.6f), words, left, area.getY() + rulerY - 9.0f);
                }
            }
        }
        g.setColour(ink.withAlpha(0.15f));
        g.fillRect(wave.getX(), yc - 0.5f, wave.getWidth(), 1.0f);
        // the wave: both sides in one lane, levelled to its loudest; dim outside Start to End, bright inside
        float loudest = 0.05f;
        for (std::size_t b = 0; b < r.low.size(); ++b)
            loudest = std::max({ loudest, -r.low[b], r.high[b] });
        const auto outline = [&r, loudest](juce::Rectangle<float> box, double from, double to)
        {
            juce::Path path;
            const int columns = std::max(1, juce::roundToInt(box.getWidth()));
            std::vector<float> tops(static_cast<std::size_t>(columns)), foots(tops.size());
            const double per = (to - from) * r.frames / columns;
            for (int c = 0; c < columns; ++c)
            {
                const double f0 = (from + (to - from) * c / columns) * r.frames;
                const int a = static_cast<int>(std::floor(f0)), b = std::max(a + 1, static_cast<int>(std::floor(f0 + per)));
                float lo = 0.0f, hi = 0.0f;
                if (b - a >= 2 * Recording::block)
                {
                    const int ba = std::max(0, a / Recording::block), bb = std::min(static_cast<int>(r.low.size()), b / Recording::block + 1);
                    for (int k = ba; k < bb; ++k)
                    {
                        lo = std::min(lo, r.low[static_cast<std::size_t>(k)]);
                        hi = std::max(hi, r.high[static_cast<std::size_t>(k)]);
                    }
                }
                else
                    for (int f = a; f <= b; ++f)
                        for (int ch = 0; ch < std::max(1, std::min(2, r.channels)); ++ch)
                        {
                            const float v = r.at(f, ch);
                            lo = std::min(lo, v);
                            hi = std::max(hi, v);
                        }
                tops[static_cast<std::size_t>(c)] = box.getCentreY() - hi / loudest * box.getHeight() * 0.5f;
                foots[static_cast<std::size_t>(c)] = box.getCentreY() - lo / loudest * box.getHeight() * 0.5f;
            }
            path.startNewSubPath(box.getX(), tops[0]);
            for (int c = 0; c < columns; ++c)
                path.lineTo(box.getX() + static_cast<float>(c) + 0.5f, std::min(tops[static_cast<std::size_t>(c)], box.getCentreY() - 0.5f));
            for (int c = columns; c-- > 0;)
                path.lineTo(box.getX() + static_cast<float>(c) + 0.5f, std::max(foots[static_cast<std::size_t>(c)], box.getCentreY() + 0.5f));
            path.closeSubPath();
            return path;
        };
        const auto waveBox = juce::Rectangle<float>(wave.getX(), yc - half, wave.getWidth(), 2.0f * half);
        const auto line = outline(waveBox, viewFrom, viewTo);
        const float xs = xOf(shownOf(values.start)), xe = xOf(shownOf(values.end));
        g.setColour(ink.withAlpha(0.28f));
        g.fillPath(line);
        {
            juce::Graphics::ScopedSaveState inside(g);
            g.reduceClipRegion(juce::Rectangle<float>(std::min(xs, xe), area.getY(), std::abs(xe - xs), area.getHeight()).getSmallestIntegerContainer());
            g.setColour(ink.withAlpha(0.92f));
            g.fillPath(line);
        }
        kit::noteDrawn("wave", waveBox, "sample");
        // the loop tinted: the settings' loop on a generated sample, a recording's own loop
        std::optional<std::pair<double, double>> loopPlaces;
        if (loopShown())
            loopPlaces = std::pair { shownOf(values.loopStart), shownOf(values.loopEnd) };
        else if (values.loop && r.zone != nullptr && r.zone->loopEnd > 0)
            loopPlaces = std::pair { r.zone->loopStart / frames(), r.zone->loopEnd / frames() };
        if (loopPlaces.has_value())
        {
            const float a = xOf(std::min(loopPlaces->first, loopPlaces->second)), b = xOf(std::max(loopPlaces->first, loopPlaces->second));
            g.setColour(hue.withAlpha(0.3f));
            g.fillRect(juce::Rectangle<float>(a, wave.getY(), b - a, wave.getHeight()));
        }
        // the selection: darkened, its ends in ink; while dragged, its times over it
        if (selected.has_value())
        {
            const float a = xOf(selected->first), b = xOf(selected->second);
            g.setColour(tagInk.withAlpha(0.35f));
            g.fillRect(juce::Rectangle<float>(a, wave.getY(), b - a, wave.getHeight()));
            g.setColour(ink);
            g.fillRect(a - 0.75f, wave.getY(), 1.5f, wave.getHeight());
            g.fillRect(b - 0.75f, wave.getY(), 1.5f, wave.getHeight());
            if (offKind == Off::select)
            {
                const auto words = timeText(selected->first) + " to " + timeText(selected->second) + dotWords
                                   + juce::String((selected->second - selected->first) * seconds, 2) + " s";
                const float w = widthOf(monoFont(11.0f), words) + 16.0f;
                const float left = juce::jlimit(wave.getX(), wave.getRight() - w, 0.5f * (a + b) - 0.5f * w);
                const juce::Rectangle<float> plate { left, wave.getY() + 8.0f, w, 20.0f };
                g.setColour(tagInk.withAlpha(0.85f));
                g.fillRoundedRectangle(plate, 4.0f);
                g.setColour(ink.withAlpha(0.5f));
                g.drawRoundedRectangle(plate.reduced(0.5f), 4.0f, 1.0f);
                letterCaps(g, monoFont(11.0f), ink, words, plate.getX() + 8.0f, plate.getCentreY());
            }
        }
        // a user file's slices: a line each in the hue, its key on a tag below
        for (const auto& [place, key] : slicePlaces())
        {
            const float x = xOf(place);
            if (x < wave.getX() - 1.0f || x > wave.getRight() + 1.0f)
                continue;
            g.setColour(hue);
            g.fillRect(x - 0.75f, wave.getY(), 1.5f, wave.getHeight());
            const float w = std::ceil(widthOf(tagFont(), key)) + 10.0f;
            const juce::Rectangle<float> tag { x, area.getY() + flagFoot + 2.0f, w, tagHeight };
            g.fillRoundedRectangle(tag, 3.0f);
            letterCaps(g, tagFont(), tagInk, key, tag.getX() + 5.0f, tag.getCentreY());
        }
        // the flags: Start and End on top in ink, Loop start and Loop end below in the hue; the crossfade's ramp
        const auto hs = handles();
        for (std::size_t i = 0; i < hs.size(); ++i)
        {
            const auto& h = hs[i];
            if (h.index == fadeHandle || h.at.x < wave.getX() - 1.0f || h.at.x > wave.getRight() + 1.0f)
                continue;
            const bool top = h.index <= endFlag;
            const auto colour = top ? ink : hue;
            const bool hot = static_cast<int>(i) == hotHandle();
            g.setColour(colour);
            const float y0 = area.getY() + (top ? flagTop : waveTop), y1 = area.getY() + (top ? waveFoot : flagFoot);
            g.fillRect(h.at.x - 0.75f, y0, 1.5f, y1 - y0);
            const auto tag = tagOf(h.index);
            g.fillRoundedRectangle(tag, 3.0f);
            if (hot)
            {
                g.setColour(top ? hue : ink);
                g.drawRoundedRectangle(tag.expanded(1.0f), 4.0f, 1.5f);
            }
            letterCaps(g, tagFont(), tagInk, partWord(h.index), tag.getX() + 6.0f, tag.getCentreY());
            kit::noteDrawn("flag", tag, partWord(h.index));
        }
        for (std::size_t i = 0; i < hs.size(); ++i)
            if (hs[i].index == fadeHandle)
            {
                const float fx = hs[i].at.x, ex = xOf(shownOf(values.loopEnd)), ry = area.getY() + waveFoot - 4.0f, rh = 44.0f;
                juce::Path ramp;
                ramp.startNewSubPath(fx, ry);
                ramp.lineTo(ex, ry - rh);
                ramp.startNewSubPath(fx, ry - rh);
                ramp.lineTo(ex, ry);
                g.setColour(hue);
                g.strokePath(ramp, juce::PathStrokeType(1.5f));
                const bool hot = static_cast<int>(i) == hotHandle();
                const auto dot = juce::Rectangle<float>(hot ? 14.0f : 10.0f, hot ? 14.0f : 10.0f).withCentre({ fx, ry - rh });
                g.fillEllipse(dot);
                g.setColour(hot ? ink : tagInk);
                g.drawEllipse(dot, 1.0f);
            }
        // the play line of the note sounding, dashed, a small triangle at its top
        if (playPlace >= 0.0f)
        {
            const float x = xOf(playPlace);
            if (x >= wave.getX() && x <= wave.getRight())
            {
                g.setColour(ink);
                for (float y = wave.getY(); y < wave.getBottom(); y += 5.0f)
                    g.fillRect(x - 0.5f, y, 1.0f, std::min(3.0f, wave.getBottom() - y));
                juce::Path mark;
                mark.addTriangle(x - 4.0f, wave.getY(), x + 4.0f, wave.getY(), x, wave.getY() + 6.0f);
                g.fillPath(mark);
            }
        }
        // the overview: the whole recording, Start and End, the loop, the part shown as a box
        {
            const auto o = overviewArea();
            g.setColour(ink.withAlpha(0.06f));
            g.fillRoundedRectangle(o, 3.0f);
            const auto ox = [&o](double place) { return o.getX() + static_cast<float>(place) * o.getWidth(); };
            g.setColour(ink.withAlpha(0.45f));
            g.fillPath(outline(o.reduced(0.0f, 3.0f), 0.0, 1.0));
            g.setColour(ink);
            g.fillRect(ox(shownOf(values.start)) - 0.5f, o.getY(), 1.0f, o.getHeight());
            g.fillRect(ox(shownOf(values.end)) - 0.5f, o.getY(), 1.0f, o.getHeight());
            if (loopPlaces.has_value())
            {
                const float a = ox(std::min(loopPlaces->first, loopPlaces->second)), b = ox(std::max(loopPlaces->first, loopPlaces->second));
                g.setColour(hue.withAlpha(0.25f));
                g.fillRect(juce::Rectangle<float>(a, o.getY(), b - a, o.getHeight()));
            }
            const juce::Rectangle<float> box { ox(viewFrom) + 0.75f, o.getY() + 0.75f, std::max(3.0f, ox(viewTo) - ox(viewFrom) - 1.5f), o.getHeight() - 1.5f };
            g.setColour(ink.withAlpha(0.1f));
            g.fillRoundedRectangle(box, 3.0f);
            g.setColour(ink);
            g.drawRoundedRectangle(box, 3.0f, 1.5f);
            kit::noteDrawn("overview", o, "box");
            const auto words = juce::String(seconds, 2) + " s in all" + dotWords + "shown " + juce::String(viewFrom * seconds, 2) + " to "
                               + juce::String(viewTo * seconds, 2) + " s";
            const float w = widthOf(monoFont(9.0f), words);
            letterOnBaseline(g, monoFont(9.0f), ink.withAlpha(0.6f), words, o.getRight() - w, o.getY() - 6.0f);
        }
        juce::ignoreUnused(span);
    }

    juce::String SampleEditor::says() const
    {
        if (shown == nullptr)
            return juce::String("picture, the sample's recording: ") + (pending != nullptr ? "being read" : "none");
        const auto& r = *shown;
        juce::String words = "picture, the recording " + juce::String(r.seconds(), 2) + " s, " + (r.channels > 1 ? "stereo" : "mono") + " in one lane"
                             + (mirrored() ? " (Reverse: the flags from its end)" : "") + "; Start at " + timeText(shownOf(values.start)) + " ("
                             + textOf(id("p2")) + "), End at " + timeText(shownOf(values.end)) + " (" + textOf(id("end")) + ")";
        if (loopShown())
            words << "; Loop on: Loop start at " << timeText(shownOf(values.loopStart)) << " (" << textOf(id("p4")) << "), Loop end at "
                  << timeText(shownOf(values.loopEnd)) << " (" << textOf(id("p5")) << "), Loop Fade " << textOf(id("p6"));
        else if (values.loop && r.zone != nullptr && r.zone->loopEnd > 0)
            words << "; Loop on: the recording's own loop, " << timeText(r.zone->loopStart / frames()) << " to " << timeText(r.zone->loopEnd / frames());
        else
            words << "; Loop off";
        words << "; shown " << timeText(viewFrom) << " to " << timeText(viewTo) << "; Snap to zero " << (snap ? "on" : "off");
        if (selected.has_value())
            words << "; selection " << timeText(selected->first) << " to " << timeText(selected->second) << (barOn ? " (its bar: Set start and end, Set loop, Zoom to selection)" : "");
        if (playPlace >= 0.0f)
            words << "; the play line at " << timeText(playPlace);
        if (const auto cuts = slicePlaces(); ! cuts.empty())
        {
            juce::StringArray each;
            for (const auto& [place, key] : cuts)
                each.add(key + " at " + timeText(place));
            words << "; " << juce::String(static_cast<int>(cuts.size())) << " slices: " << each.joinIntoString(", ");
        }
        if (readoutWords.isNotEmpty())
            words << "; dragging: " << readoutWords;
        return words + " (.start, .end, .loopstart, .loopend take a value 0 to 1 of the recording, .fade the Loop Fade, .loop the loop's start; "
                       ".select a choice 'from to'; .setstartend, .setloop, .zoom; .snap, .fit; .overview a value to centre; .wheel a value, notches in)";
    }

    juce::String SampleEditor::actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice)
    {
        if (part.isEmpty())
            return says();
        if (shown == nullptr && part != "snap")
            return "no recording yet";
        const auto handleOf = [this](int which)
        {
            const auto hs = handles();
            for (std::size_t i = 0; i < hs.size(); ++i)
                if (hs[i].index == which)
                    return static_cast<int>(i);
            return -1;
        };
        for (int which = startFlag; which <= loopEndFlag; ++which)
            if (part == partName(which))
            {
                const int h = handleOf(which);
                if (h < 0)
                    return juce::String(partWord(which)) + " is not shown (Loop is off, or the recording plays its own loop)";
                if (! value.has_value())
                    return "give a value 0 to 1 of the recording";
                const double place = juce::jlimit(0.0, 1.0, *value);
                if (place < viewFrom || place > viewTo)
                    fit();
                const auto setting = settingsOf(handles()[static_cast<std::size_t>(h)])[0];
                dragHandle(h, { xOf(place), handles()[static_cast<std::size_t>(h)].at.y });
                return "dragged (one undo step): " + juce::String(partWord(which)) + " at " + timeText(shownOf(valueOf(setting))) + " (" + textOf(setting) + ")";
            }
        if (part == "fade")
        {
            const int h = handleOf(fadeHandle);
            if (h < 0 || ! value.has_value())
                return h < 0 ? "the fade handle is not shown (Loop is off)" : "give the Loop Fade, 0 to 1";
            const double setting = values.loopEnd - 0.5 * (values.loopEnd - values.loopStart) * juce::jlimit(0.0, 1.0, *value);
            fit();
            dragHandle(handleOf(fadeHandle), { xOf(shownOf(setting)), handles()[static_cast<std::size_t>(handleOf(fadeHandle))].at.y });
            return "dragged (one undo step): Loop Fade " + textOf(id("p6"));
        }
        if (part == "loop")
        {
            if (! loopShown() || ! value.has_value())
                return loopShown() ? "give the loop's new start, 0 to 1 of the recording" : "the loop is not shown (Loop is off, or the recording plays its own loop)";
            fit();
            offKind = Off::loopBand;
            grabPlace = shownOf(values.loopStart);
            grabLoopStart = values.loopStart;
            grabLoopEnd = values.loopEnd;
            dragOff({ xOf(juce::jlimit(0.0, 1.0, *value)), area.getY() + flagFoot + 8.0f });
            endTouches();
            offKind = Off::none;
            return "the loop moved (one undo step): " + textOf(id("p4")) + " to " + textOf(id("p5"));
        }
        if (part == "select")
        {
            const auto pair = pairOf(choice);
            if (! pair.has_value())
                return "give a choice 'from to', each 0 to 1 of the recording";
            select(pair->first, pair->second);
            return says();
        }
        if (part == "setstartend" || part == "setloop" || part == "zoom")
        {
            if (! barOn || ! selected.has_value())
                return "no selection: select first (.select 'from to')";
            if (part == "setstartend")
                setStartAndEnd();
            else if (part == "setloop")
            {
                if (! setLoopButton->enabledNow)
                    return "Set loop is dim: the recording plays its own loop";
                setLoop();
            }
            else
                zoomToSelection();
            return says();
        }
        if (part == "snap")
        {
            setSnap(value.has_value() ? *value >= 0.5 : ! snap);
            return juce::String("Snap to zero ") + (snap ? "on" : "off");
        }
        if (part == "fit")
        {
            fit();
            return says();
        }
        if (part == "overview")
        {
            if (! value.has_value())
                return "give the place to centre, 0 to 1 of the recording";
            const double span = viewTo - viewFrom;
            viewFrom = *value - 0.5 * span;
            viewTo = viewFrom + span;
            viewChanged();
            return says();
        }
        if (part == "wheel")
        {
            const double around = choice.isNotEmpty() ? choice.getDoubleValue() : 0.5 * (viewFrom + viewTo);
            const double factor = std::pow(2.0, -(value.has_value() ? *value : 1.0) * 0.5);
            viewFrom = around - (around - viewFrom) * factor;
            viewTo = around + (viewTo - around) * factor;
            viewChanged();
            return says();
        }
        return "no part '" + part + "' on this picture";
    }
}
