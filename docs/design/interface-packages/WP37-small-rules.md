# WP37: four small rules from the layout draft

The specification of 0.11.2 as built: the panel's short names Oct and Res, FX send on the third fader, the lane colours and the lane's name strip joined to its lane (TODO item 66, "Small rules"; D532).
- The source is the layout draft's export of 2026-12-13 (Draft1), its values read from the file's text: `'Oct'` and `'Res'` in its card tables, `label: 'FX send'` on its third fader, `lane('Amp env', '#9d8cff', ...)`, `<span class="tab" style="background: #7fd4ff">Modulation</span>`, its `.tab` 22 wide joined to its `.lane`, and `idle = '#9fb0ba'` for a lane with nothing on.
- No engine change, no parameter, no format change.

## Oct and Res

A knob's name on a card, an opened card and the Pinned strip reads Oct for Octave and Res for Resonance, on every type that has them (Octave on every source, Resonance on Noise, TB-303, Ladder, SVF and Formant).
- The rule lives with the panel's other short names: `mainKnobs::panelShortName`, asked by `shortNameOf` after the type's own table.
- A pin letters Res in the Pinned strip while its knob carries the setting's own name; a renamed knob keeps the name it was given.
- The whole word stays everywhere else: the DAW's names (A G1 Octave, A P1 Resonance, a pinned knob's 1 Resonance), the hint line, the knob's box, the Matrix, the controller's pages and the MCP's parameter names.
- read_screen says both, as the Arp lane's knobs do: `knob, Resonance (printed Res) = 10 %`. Every card knob lettered short now says so (P Width, Pick Pos and the rest too).
- Kept: a compact card's bars keep the whole word and cut it with an ellipsis where it meets the value (D438). The layout draft has no compact cards.

## FX send

The third fader reads FX send, as the layout draft names it.
- It is a send: `volumeFx` scales each layer's `PartMix::fx`, the share of the layer that passes into the master effects; the rest joins after them (`SynthAudioProcessor.cpp`, `mix.fx *= faderGain(v.volumeFx->load())`; the engine's `SoundUnit::gainsFor` splits each layer by it). It is not the effects' return level.
- The panel's fader, its hint ("drag: FX send fader"), the controller setup's step and read_screen's CONTROLLER line say FX send.
- Kept: its meter is still "Effects meter", as it reads the master effects' bus after the last effect; the DAW's name stays "Effects Volume"; the MCP's names stay `fader.effects` and `volumeFx`; the MiniLab's screen keeps its own word.

## The lane colours

Ice, as the layout draft draws it:
- The Modulation lane's strip #7fd4ff, the Amp env and Filter env strips #9d8cff, their words in the label ink #0d1114 (11.53 and 6.89 to 1).
- The modulator panel (the draft's display) draws the shown source in its own colour: its name, its picture and now its knobs' arcs (an LFO #7fd4ff, an envelope #9d8cff; the arcs were the cards' pink).
- Where the blue or the purple is words on the pale card, it is darkened in its hue: an LFO's name #006ba2 (4.54 to 1 on the card #dce5ea; #7fd4ff was 1.29), an envelope's #5c3fff (4.55; #9d8cff was 2.15). The name's arrow takes the same colour. No thin line in these colours lies on a pale plate.

Fresh, the same hues on its own ground:
- The Modulation lane's words and its dashed "+ Add modulator" tile #7fd4ff (9.10 to 9.88 to 1 on its lanes), the envelope lanes' words #b3a6ee, Fresh's envelope colour, hue 251 to the draft's 249 (6.85 to 7.44).
- The modulator panel's words and the chips keep Fresh's source colours, which read on its card: an LFO stays Fresh's teal #5fd0c0 beside the blue strip, as changing it would move every LFO rest dot and span too (in TODO item 66).

A modulation source keeps its colour on the knobs: the rest dot, spans and the Matrix are unchanged.
- A pinned setting's knob and tag in the Pinned strip take its lane's colour: Env 1's and Env 2's the purple, the Modulation lane's sources' the blue (they took the old violet of the Modulation lane).
- Kept: Fresh's Modulation lane keeps its violet tint #221d33 under the blue words (in TODO item 66).

## The name strip

A lane's name strip is its left edge: 22 wide from the lane's left, the lane's full height, its left corners the lane's 8, its right edge square on the lane with no ground between.
- Sources, Filters and the layer's effects from 16 to 38; Amp env and Filter env from 922 to 944; Modulation from 16 to 38.
- The cards keep their places: 40 in the left lanes, 946 in the right column, 2 after the strip (the draft has 6). The modulator panel's section starts at 38.
- The strip is the label's click spot, as before; its words upright and centred, as before. Lit under the pointer it is ringed inside its shape.
- On Fresh there is no fill: the words stand in the same 22.
- The Master effects tab inside the effects lane keeps its place and its 16; it goes grey the same way.

Grey while nothing in the lane is on:
- Sources and Filters: no slot filled and switched on (all off, or the lane empty). The layer's effects: none of its six on. Master effects: none of the master's on.
- Amp env, Filter env and Modulation never go grey: Amp EG and EG always play, and the draft keeps the Modulation strip blue.
- Ice: #5b717f, the draft's grey #9fb0ba darkened in its hue, 3.12 to 1 against the lane #c0ccd3 (the draft's 1.36). The label ink on it would be 3.71, so its words are #f4f8fa, 4.78 to 1.
- Fresh: the words #7c94a1, the same hue, 4.71 to 5.12 to 1 on every lane (the draft's grey 6.7 and more, which reads as lit).
- read_screen's row labels say "its strip in the lane's colour" or "its strip grey (nothing in the lane on)".

## The contrast pairs

- Ice grey strip #5b717f against the lane #c0ccd3: 3.12 to 1; its words #f4f8fa on it: 4.78.
- Ice LFO words #006ba2 on the card #dce5ea: 4.54; envelope words #5c3fff on it: 4.55.
- Ice strip words #0d1114 on #7fd4ff: 11.53; on #9d8cff: 6.89.
- Ice #7fd4ff strip against the lane: 1.00, as the draft draws it; it stands apart by its hue only. #9d8cff: 1.68.
- Fresh grey words #7c94a1 on the lanes: 4.71 (Filters) to 5.12 (Modulation).
- Fresh blue words #7fd4ff: 9.10 to 9.88; purple words #b3a6ee: 6.85 to 7.44.

## Pictures

panel-rules-open, panel-rules-lanes (the lanes' left edges at 2x, the Filters switched off so its strip is grey) and panel-rules-names (the opened VA card with Oct over the Ladder card with Res, at 2x), Ice, then -fresh.
