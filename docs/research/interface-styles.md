# Interface styles

Research for the look of the new interface (TODO 42), 2026-11-28, for the styling round that comes last.
The layout is settled in `docs/design/INTERFACE_PLAN.md`; only the look is in question here.
The look was chosen the same day (D375): see "The user's picks" below. The sections before it are the research as it stood.

Since 0.10.0: the etched look with its graphite and silver themes was replaced by two new looks, Fresh (dark) and Ice (light); a project saved in Graphite opens in Fresh, one saved in Silver in Ice. The macro strip is the Pinned strip since 0.10.3.

## What is out there

Photorealistic hardware: Arturia V Collection, Universal Audio, u-he Diva and Repro, Acustica.
- Rendered panels, lighting, reflections, sometimes wear.
- It works when the plugin copies one known unit, because its owner can start at once (LANDR).
- It "can seem more problematic" when there is no real unit behind it (LANDR).
- Complaints: "way too busy", reflections on knobs and screens, unlit buttons that cannot be read, small blurry text on older Arturia screens.
- Cost: bitmaps at several sizes; a 125 % screen scale is the hardest case; resizing only in fixed steps.

Flat and drawn: Valhalla, FabFilter, Vital, Pigments, Ableton's and Bitwig's devices.
- Solid colours, drawn controls, displays that carry the information.
- Audio Damage: drawing by code forces a look that is "very clear in its intent" and scales from a phone to a 5K screen.
- Sound On Sound praises Pigments for colour per modulation source, moving scopes, rings on knobs, and unused sources staying dark.
- Complaints: it can look "half-assed" among many knobs, "GUIs for toddlers", Valhalla "cartoonish".
- Cost: the cheapest to scale; the cost is processor time on every repaint.

Flat with a touch of depth: TAL-U-NO-LX, Baby Audio BA-1, VCV Rack, Goodhertz, Auburn Sounds.
- Drawn, but with panels, a little shadow, lamps, lettering as on hardware.
- The most favoured middle in KVR threads: "flat with a touch of depth" instead of heavy renders; even flat interfaces keep shadows and virtual lamps.
- TAL-U-NO-LX: a hardware-shaped panel drawn as vectors, and "more GUI contrast for better readability" in its changelog.
- Goodhertz makes typography the material. Auburn Sounds lights a drawn panel like a video game.

Soft, embossed controls (neumorphism).
- Widely criticised for low contrast; it usually fails the 3:1 contrast rule for controls.
- No shipping plugin praised for it was found.

Character looks: Aberrant DSP (early Mac OS, a napkin sketch), Synplant's plant, Puremagnetik's art.
- Memorable and polarising on purpose: one maker wants users to decide "is this for me or hell no" (MusicRadar).
- Synplant 2 is called easy to use but "a little dated".

Skins and themes: u-he, Surge XT, Vital, Serum 2.
- u-he's synths have large skin libraries: dark, light, flat, monochrome, high contrast.
- Zebra 3's first new look, "bright, saturated colours on dark, grey backgrounds", drew criticism for lettering that was hard to read; light and high-contrast themes are asked for.
- Surge's default was hard on one user's eyes; the answer was its dark skin. Bitwig's fixed dark scheme is called "eye-strain-inducing" by one user.
- Users make and share skins; how many use them is not known.

## The trend

- Developers in MusicRadar (July 2025) predict simpler, faster interfaces, "consciously moving away from traditional skeuomorphic UI elements".
- Baby Audio there: "the most exciting plugins are not emulations anymore".
- Users still split: a 2026 KVR thread has people who want the hardware look and people who only want "clear, and well laid out".
- The recurring view on KVR: layout matters more than style. Valhalla is good "because they are thoughtful", not because it is flat.

## What people complain about

- Text and icons too small, or text that does not scale.
- Too dark with no contrast; switched-off items unreadable; grey on grey.
- A window that cannot be resized, or looks right on a laptop and wrong on a 4K screen.
- Eye strain after two or three hours.
- Red, purple and green that some cannot tell apart, red on black above all.
- Busy renders and reflections on the parts that move.
- No complaint about bright light themes at night was found; the requests go the other way, for a light theme.

## Readability, whatever the look

- At least 3:1 contrast for control outlines, state lamps and display lines against what is next to them (WCAG 1.4.11).
- Colour never alone: a second cue such as a label, a line style or a shape (WCAG 1.4.1).
- A colour-blind-safe set for the sources (Okabe-Ito), and about seven colours at most that must be told apart.
- Text of 13 points by default and never under 10 (Apple's sizes for the Mac).
- Unused sources dim, so the active ones carry the colour.
- Nothing decorative on or behind the parts that move.

What this means for the mock-up as it stands.
- It gives 23 sources a colour each, far more than seven. The eight macros and the five sources per note cannot all differ by colour alone.
- Its smallest text is 9 pixels on the card knobs, under the 10-point floor.
- Both are for the styling round.

## What is practical in JUCE

- Draw solid parts as vectors; keep gradients and shadows in an image rebuilt only on resize (JUCE forum).
- Blurred drop shadows are "very expensive"; the melatonin_blur library caches them.
- A window that resizes freely is easy once everything is drawn; some older hosts misbehave when a plugin resizes.
- JUCE 8 and later draw through the graphics card on Windows by default; reports on its speed are mixed.

## What CoolSynth could offer

Drawn side by side in `docs/design/mockups/coolsynth-styles.html`: one slice of the interface in each of the five looks below.

Clean and flat, as the mock-up is now.
- The Pigments and Vital family: dark surface, one colour per section, colour carrying the modulation.
- Its strength is the clarity the user already likes. Its risk is looking anonymous.

Flat with a touch of depth.
- The same layout, with cards as slightly raised panels, knobs with a cap and a soft shadow, small lamps for on and off, displays set in like little screens.
- The middle most users ask for, and still all vectors.

A light theme and a high-contrast theme beside the dark one.
- Not a look of its own: a second and third set of colours for whichever look is chosen.
- It answers the commonest complaints. Each theme has to be checked on every screen of the interface.

A character look.
- Typography as the material, as Goodhertz does, or a look borrowed from an old computer.
- Memorable, and it splits people on purpose.

Our own etched panel, as CoolSynth 808 and 303 have it.
- A dark machined panel, capital lettering as silkscreen, hardware knobs with tick marks, the circuit's traces etched behind the controls, one orange accent; the 303 has four themes of it (graphite, silver, steel, olive).
- It would make the three apps one family.
- What the research says against it here: a hardware look on a synth that copies no single unit is the questionable case, and on the 808 the traces are the real circuit while this synth has no one circuit to show.
- Traces behind knobs that carry rings and moving dots would put decoration behind the parts that move.
- A version worth drawing: the etched panel for the frame and the lettering only, the cards and displays kept clean.

Photorealistic hardware is left out: it needs bitmaps at every size, and this interface is drawn and resizes freely.

## The user's picks, 2026-11-28

- The look: our own etched panel, as drawn as look 5 on `docs/design/mockups/coolsynth-styles.html` ("your mockup is beautiful").
  - With the orange loosened, or other options explored.
  - Passed over: flat with a touch of depth (the recommended one), clean and flat, the character look.
- Themes: dark and light. The light one not too white: light grey or silver, with enough contrast and not ugly.
  - Passed over: dark only; dark, light and high contrast.

A first try at those picks, rejected: `docs/design/mockups/coolsynth-etched.html`.
- It redrew the panel as well as recolouring it: a value arc inside the tick marks, a metal cap on light panels, ticks further out, scopes in small dark screens, traces at the edges.
- The user: the original is much more beautiful; the inner ring on the knobs is ugly; do not destroy the original.
- The file is kept for the record. It is not the look.

The look as picked: `docs/design/mockups/coolsynth-etched-colour.html`.
- Every panel on that page is look 5 of the looks page itself, shown through a window, with only colour values swapped. Nothing is redrawn: the knobs are plain black with tick marks and a pale pointer, no value arc.
- Where colour goes: a slot's tag, the line on its little screen, and each modulation ring. Knobs, lettering and the amber numbers stay as drawn.
  - Passed over: also the knobs' pointers; also a thin line under a card's title; also the numbers.
- The set of colours, "warm panel, cool movement": sources stay orange (#e8742a), filters a yellow ochre (#e3b341); everything that moves is cool: macro rings blue (#6db7ff) and green (#9fd06a), the envelope violet (#b3a1f2), the LFO blue-green (#5cc4b8).
  - Passed over: only the filters turning blue; six quiet colours; the original's orange and yellow alone.
  - Effects and the other macros and sources have no colour yet; they follow the same rule, warm for the sound's path and cool for what moves it.
- The light theme: silver, the 303's, with paler plates; knobs stay black and the little screens stay dark.
  - Measured on the page: lettering 10.4:1 on the panel and 14.0:1 on a card, numbers 4.9:1, rings 4.4:1 and 4.5:1, the source strip's lines 4.4:1 and 3.9:1 (needed: 4.5 for lettering, 3 for rings and lines).
  - On a light panel the moving colours take darker forms (blue #1f63c4, green #3f7410, violet #6548c8, blue-green #0a756d).
  - Passed over: warm grey; steel, whose LFO line measured 2.7:1.
- Little was found online on using colour sparingly on hardware-like panels: Eurorack makers each code their own way and there is no standard.

The value mark: `docs/design/mockups/coolsynth-etched-arcs.html`.
- The user wants a knob's value shown after all, with a switch in Prefs to turn it off for a clean panel.
- The page adds each option's mark to the original knobs (again through windows onto the looks page), in dark and in silver, on the macros, a source card and the Ladder card.
- First picked: a hairline along the tips of the tick marks, in the lettering's colour, a macro's knob in the macro's colour.
- Then changed by the user to the line inside the tick marks, and from there, in two more steps, to what stands (the row marked as the user's pick on the page):
  - a pale printed line all the way round, between the knob and its tick marks, a hair further out than first drawn;
  - on it a thick band up to the pointer, 3.4 wide, covering the feet of the tick marks;
  - the band in a strong bright colour: the panel's orange on a card, the macro's own colour on a macro's knob. A thin dark line "doesn't work";
  - on silver the macros' blue and green brighter (#2a84ff, #2fb24a) than the darker forms first drawn.
- A macro's knob is the one place that says which colour that macro has, so a ring elsewhere can be traced back to it.
- Passed over: lit tick marks; the line along the tick tips; a printed wedge; a soft band; the band in a dark groove as the 303's knobs have; the thinner band; amber or the lettering's colour for the band.
- On silver the bright orange lies on a pale plate, where it is bright but not dark: its contrast is by colour more than by lightness. The user chose it knowing that.
- Hardware shows a value with a ring of lamps around the knob (an "LED collar"); no source was found on printed scales and wedges, so those were drawn from the idea alone.

The whole window: `docs/design/mockups/coolsynth-etched-window.html`.
- Seven states (lid closed, lid open, a card unfolded with a knob's box, compact and folded, the Matrix as list and as grid, the browser), each in graphite and silver.
- It takes the approved look as it is: at load it reads the looks page for the style sheet, the gradients and the drawing functions, and the value-arc page for the picked colours. Nothing approved is copied.
- Its own, after CoolSynth 303's buttons, displays and section heads: the top bar, the live picture, the lists, the tabs, the empty slots, the Matrix, the browser, the keys.
- Picked by the user on it:
  - the design stays 1280 wide; a card's little screen narrows from 96 to 68 so four cards fit (over 1408 wide with the card untouched, or three cards across);
  - effects take a third warm colour, a brick red (#d8553a); the Amp and Notes tags stay plain (over all plain, or effects cool);
  - the Matrix list with each routing as a line from its source to its target, the amount on a slot in the source's colour, grouped by layer under numbered heads; the grid as a pin board with a lit lens per routing, larger for a larger amount, and a ring for a fixed connection. A first try as a plain table "could be nicer";
  - the sound list and the browser as rows printed on a plate with a lens lit for what is chosen. A first try as dark displays with an orange bar was not liked.
- The unfolded card: the first drawing, an outlined panel hanging under the card, was "ugly and does not fit", though better in silver. Drawn again as the same plate grown downward over what is below it, its further knobs in rows under the main four; the user: it fits.
- Shadows, picked from a switch on the page: crisp. The others stay on the switch for comparison.
  - Plates (the macro strips, cards, chips, lists) sit on the board: a light top edge, then a hard shadow 2 down at 55 % black and another 4 down at 22 %; on silver 24 % and 10 %.
  - The glass and the little displays are set in: a hard black edge 2 deep at the top, a light line under the bottom edge.
  - What floats (an unfolded card, a knob's box): a hard shadow 5 down at 45 % and another 11 down at 20 %; on silver 26 % and 11 %.
  - No blur anywhere, so every shadow is a solid shape, as the architecture asks.
  - Passed over: the approved slice's near-flat edges; soft blurred shadows; only the glass deep; a shadow thrown to one side.
- Sizes in that drawing: 1280 by 610 with the lid closed, 1280 by 1068 open, 1280 by 715 with both rows compact and the three rows folded.
- This drawing's defaults, not asked: a setting with a middle (Pan, Pitch, Fine, Brightness, Space) starts its value band at the middle; macro 3's sky blue and macro 4's lilac are stand-ins; long source names wrap in the strip's narrow chips.

The live picture: `docs/design/mockups/coolsynth-etched-glass.html`.
- A first try, a row of separate little screens, was "a bit ugly". One dark glass with the chain drawn in it was liked.
- The user's idea from there: the glass has things printed on it (the layer letters, the tags, the names, the arrows, "Out") and under it is a real screen; print and screen differ subtly.
- Four versions were drawn, each on graphite and silver: windows in a glass painted black from behind; one screen under clear glass with a printed scale; gold print over an amber screen; a screen of dots.
- Picked: one screen with a printed scale (version 2), with the arrows printed in amber, the scale's colour as drawn, and the screen as a slightly lighter patch under each trace and under the meter, the glass darker between them ("reading A" on the page).
  - Passed over: one long lighter screen; the windows in painted glass (the recommended one); gold and amber; dots.
- What is printed never moves, so it belongs to the section's kept image; only the patches' contents are drawn per frame.
- The print has a faint shadow under it and a faint reflection crosses the glass; both are still.
- Oscilloscopes print their grid on a plate in front of the tube, and old tuner dials layer printed glass over a lit scale; that is where the idea is at home.

Noted by the user for later: on silver the compact card's lettering looks thinner and harsher than on the dark panel.
- Light shapes on dark look larger than dark shapes on light (the irradiation illusion), and some systems also render light text thicker.
- The usual fix is a different weight per theme, or a font with a grade axis. Parked in TODO 42.

## Not verified

- Whether any plugin ships a soft, embossed look that users praise.
- How many people use skins where they exist.
- Reddit and Gearspace could not be read; several JUCE sources are from 2016 to 2019.

## Sources

- https://www.musicradar.com/music-tech/plugins/the-biggest-driver-right-now-is-people-wanting-everything-fast-predicting-the-future-evolution-of-plugin-design
- https://blog.landr.com/skeuomorphism-plugins
- https://www.kvraudio.com/forum/viewtopic.php?p=7545507 (flat with a touch of depth)
- https://www.kvraudio.com/forum/viewtopic.php?p=9276397 (the 2026 thread on hardware looks)
- https://www.kvraudio.com/forum/viewtopic.php?p=8700079 (what people complain about)
- https://www.kvraudio.com/forum/viewtopic.php?p=9232755 (Zebra 3's colours)
- https://www.production-expert.com/production-expert-1/plugin-designs-why-we-love-some-and-hate-others
- https://www.audiodamage.com/blogs/news/procedures
- https://www.soundonsound.com/reviews/arturia-pigments
- https://tal-software.com/products/tal-u-no-lx
- https://www.soundonsound.com/reviews/baby-audio-ba-1
- https://www.auburnsounds.com/blog/2016-09-16_PBR-for-Audio-Software-Interfaces.html
- https://u-he.com/PatchLib/skins.html
- https://surge-synthesizer.github.io/skin-library
- https://cdm.link/2024/07/bitwig-themes/
- https://en.wikipedia.org/wiki/Neumorphism
- https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast
- https://www.w3.org/WAI/WCAG21/Understanding/Use-of-Color.html
- https://data.europa.eu/apps/data-visualisation-guide/colour-for-categories
- https://forum.juce.com/t/how-do-you-make-beautiful-plugin-guis/8483?page=2
- https://forum.juce.com/t/what-is-the-proper-retina-strategy/16775
- https://github.com/sudara/melatonin_blur
- https://musicradar.com/news/aberrant-dsp-digitalis-plugin
- https://siegal.bio.nyu.edu/color-palette/ (the Okabe-Ito colours)
- https://sdiy.info/wiki/Banana_jack_colour_schemes (colour codes on modular panels: no accepted standard)
- https://vcvrack.com/manual/Panel (VCV Rack's panel guide: flat, short labels)
- https://electronicmusic.fandom.com/wiki/LED_collar (a ring of lamps showing a knob's value)
- https://www.soundonsound.com/reviews/arturia-matrixbrute (the lit matrix of the MatrixBrute)
- https://blog.teledynelecroy.com/2014/09/back-to-basics-using-display-graticule.html (an oscilloscope's printed grid)
- https://siliconchip.com.au/Issue/1988/December/Restoring+the+dial+mechanism (layered printed dial glass)
- https://nerdy.dev/adjust-perceived-typepace-weight-for-dark-mode-without-layout-shift (the irradiation illusion; a grade axis per theme)
