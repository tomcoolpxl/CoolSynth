# Modulation on a knob: what other synths show

Research for D420's open point, 2026-12-04: whether a knob should show the band, the ring and the dot, and what a very narrow card's small knob shows.
The page that explains it and asks the questions is `docs/design/mockups/coolsynth-etched-modulation-explained.html`.

A modulated knob can show three things.
- Where it is set: on CoolSynth the orange band and the pointer.
- How far a modulation moves it: the range, on CoolSynth the ring in the source's colour.
- Where it is at this instant, the value the engine uses: on CoolSynth the dot (D382, D387).

## What each synth shows

Ultra (a browser synth) shows all three as CoolSynth does.
- A ring around the knob "representing the amount that the mod source will affect it", and a white dot that "indicates the current value ... the synth engine is using" ([Ultra help, Modulation](https://ultra.audio/help/synth/modulation/modulation)).
- No switch for the dot is mentioned.

Native Instruments' Erosia shows all three, with the dot outside the knob.
- "a gray outer ring ... indicates the global amount of modulation", and "the second dot outside the knob shows the modulated value in real time"; with no modulation playing the dot "simply follows the knob's main cursor" ([Erosia guide, Modulating your sound](https://docs.native-instruments.com/online-guides/erosia-user-guide/en/modulating-your-sound)).

Arturia Pigments shows the set value and the moving value at rest, and the range when you point at it.
- Its manual's table of knob states: with no modulation the "Mod ring shows non-zero value as solid color"; with one or more, a "Thin marker (static or moving) in mod ring"; hovering a target with a source selected shows the range as a thick line in the source's colour ([Pigments 1.1 manual, 11.1.2.2](https://downloads.arturia.net/products/pigments/manual/pigments_Manual_1_1_0_EN.pdf)).
- An LFO's range grows "in both directions from the current position of the parameter knob", as D420 picked (same manual, 11.1.2.2).
- The range ring is dragged to set the amount and takes the source's colour ([AudioTechnology review](https://www.audiotechnology.com/reviews/arturia-pigments)).
- A yellow outline users took for modulation is the sound designer's suggested range, switched off with the bulb ([Arturia forum](https://forum.arturia.com/t/what-is-yellow-ring-around-knob-not-lfo-mod-apparently/1508)).

Vital draws the moving value as an arc from the set value, and the amounts as handles for the chosen source.
- Read from its GPL source: the modulation meter draws an arc from the knob's own value to the modulated value, recomputed from the engine's value on each redraw; a separate amount arc can spread both ways around the set value ([modulation_meter.cpp, a copy of Vital's source](https://cdn.jsdelivr.net/npm/vita-node@1.1.0/src/interface/editor_components/modulation_meter.cpp)).
- Vital "will display just the draggers of a selected source" (a developer on the [HISE forum](https://forum.hise.audio/post/115955)).
- A user calls the amount ring "troublesome": it "goes around twice for '-1' to '+1'" and the sign cannot be read at a glance; another user says the empty side shows the sign ([Vital forum](https://forum.vital.audio/t/modulation-amount-rotary-indicator-confusing/9513)).
- No switch for the moving arc found.

FabFilter Twin 3 draws one indicator that starts at the knob and moves.
- "The level indicator originates from the current knob/slider position, and shows the range of modulation"; it "visualizes how the knob is dynamically changing due to the current modulation signal", in the source type's colour ([Twin 3 help, Modulation visualization](https://www.fabfilter.com/help/twin/using/modulationvisualization)).
- No switch for it is mentioned; the only option there hides the source flow.

Bitwig's devices show the range and the moving value.
- "Even the current value of a modulated parameter is visible", with "cyan markers showing the current state of things" ([Bitwig guide, The Unified Modulation System](https://www.bitwig.com/userguide/latest/the_unified_modulation_system)).
- The footer shows the set value and, in brackets, "the applied value of the parameter after all modulator signals are added" ([Bitwig guide, The window footer](https://www.bitwig.com/userguide/latest/the_window_footer/)).
- A blue arc on a modulated knob is in [Sound On Sound's Bitwig Studio 2 review](https://www.soundonsound.com/reviews/bitwig-studio-2); a blog calls it a "live-modulated blue outline" (Admiral Bumblebee, only its search snippet: the page refused the fetch).
- The exact shapes of the moving mark could not be read from a manual.

Serum shows the range only, for the chosen source.
- "A blue halo will appear around the Pan knob. This is indicating the LFO1 Depth"; "a grey arc as well on controls which have a modulator assigned, but not the currently selected mod source"; a negative amount changes the halo's hue; a bypassed one turns grey (Serum 1 manual, [a copy of Xfer's PDF](https://s3.amazonaws.com/decembercymatics/Serum_Manual.pdf)).
- The small blue arc at the knob's top left is a handle: dragging it sets the depth (Xfer on [its forum](https://www.xferrecords.com/forums/posts/58508)).
- Nothing in the manual moves with the modulation.
- Serum 2: its notes list "Matrix displays modulations dynamically" ([What's New in Serum 2](https://static.xferrecords.com/Serum%202%20What's%20New.pdf)); whether its knobs show the moving value could not be confirmed from the web manual ([Using knobs and sliders](https://xferrecords.com/web-manual/serum-2/using-knobs-and-sliders)).

Native Instruments Massive X shows the range only.
- A "color-coded ring or line" beside a control shows "the amount of modulation applied" and which kind of source it is ([Massive X manual, Modulation](https://docs.native-instruments.com/online-guides/massive-x-manual/en/modulation)).
- Nothing about a moving value.

u-he (Zebra 3, Uhbik 2; Hive not found) shows the range only.
- Zebra 3: a coloured arc around the knob for the depth; a user reports it shows only the positive side of a bipolar LFO, and another that "there is no visual feedback ... You can view any mod source in the scope" ([KVR, Zebra3 visual feedback](https://www.kvraudio.com/forum/viewtopic.php?p=9266031)).
- Uhbik 2: a user asked for the ring to show the real modulation "like in Bitwig"; u-he's Viktor: "I doubt we'll have that", pointing to the scope ([KVR, uhbik 2 visual feedback](https://www.kvraudio.com/forum/viewtopic.php?p=9185897)).
- Hive 2's guide could not be read; its product page names drag and drop and the scope for showing modulation ([u-he, Hive 2](https://u-he.com/products/hive/)).

Kilohearts Phase Plant marks the knob and gives the amount its own small knob.
- "The modulated control will turn to an orange color"; an orange modulation knob beside it sets the amount; the range of each modulation is drawn in the right-click menu, not on the knob ([Kilohearts docs, Modulation](https://kilohearts.com/docs/modulation)).
- Whether the knob shows the moving value is not stated.

Surge XT tints the slider and draws the range only while routing.
- The "shade of blue on its tray indicates whether the parameter is modulated and by which source"; the depth slider and the range bar appear in routing mode ([Surge XT manual](https://surge-synthesizer.github.io/manual-xt/)).
- No moving value on the slider is described; the modulation list's "Value Display" option sets how much of the values it prints.

The ASM Hydrasynth (hardware, with screens) shows numbers.
- On a macro's page the screen shows the destinations, the button value and the depth as numbers ([Hydrasynth manual, page 69](https://www.manualslib.com/manual/1747522/Ashun-Sound-Machines-Hydrasynth.html?page=69)); no ring or moving value on the knobs or screen was found.

## What is common, and what users say

Range: nearly all draw it on or beside the knob.
- Several show it only for the chosen source or while pointing (Serum's halo, Pigments, Vital's handles).
- Phase Plant and Minimal Audio's Current put the amount on a small knob beside the control instead ([Current manual](https://manual.minimal.audio/current-manual/modulation/modulation-system)).

The moving value: about half the synths looked at show it on the knob, the newer ones mostly.
- As a dot or marker: Ultra, Erosia, Pigments.
- As an arc or indicator that starts at the set value: Vital, FabFilter Twin 3, Bitwig.
- Not at all: Serum 1, Massive X, Zebra 3, Surge XT, Phase Plant (as far as its docs say), the Hydrasynth.

What users say.
- Asked for: users of Zebra 3 and Uhbik 2 ask for live movement on the knob and name Bitwig as the model (both KVR threads above).
- Found hard: reading an amount's sign on Vital's ring (Vital forum above); dragging handles on Vital whose connection is unclear, "it can be confusing as to which dragger is for which connection" (HISE forum above).
- Found distracting: a Bitwig user, of plugin knobs turning with an LFO, "I don't want other knobs constantly moving while I do some subtle tweak", asking for a key to stop the animation ([KVR, 2014](https://www.kvraudio.com/forum/viewtopic.php?p=5705977)).
- No synth looked at offers a switch for the moving value on its knobs; none of the threads asks the meaning of a dot.

## For CoolSynth

The three marks as decided (band, ring both ways, dot) are the same set Ultra and Erosia draw, and what Pigments and Bitwig show in substance; they are not unusual.
- The dot the user saw "higher than the ring" was the one-way ring of the questions page: the LFO swung below the value, outside the ring. With the ring both ways (D420) the dot always stays on it.
- The dot also carries moves that have no ring: Brightness moving a Cutoff, Space moving the effects' Mix (D382).
- The moving arc from the set value (Vital, Twin) is the one common other form; it ties the moving mark to the band.

Not found or not checked.
- Serum 2's and Phase Plant's knobs while playing; Hive 2's guide; the exact shape of Bitwig's moving mark.
- Nothing was tried in any of these programs; all of the above is from manuals, source code and forums.
