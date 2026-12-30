# The prototyping kit

The kit draws CoolSynth's panel in a web page, at its true size, from a handful of HTML elements.

A prototype is one page built on it: one whole design, its look included.

The lead reads every control of a page from the kit's own list, so nothing in a design has to be guessed.

The kit is new for 0.12.2 and shares nothing with the older mock-up pages under docs/design/mockups.

## What is in this folder

- kit.js, the kit itself: one plain script, no libraries, no build step.
- kit.css, its styles. kit.js adds it to the page by itself.
- facts.js, the engine's and the panel's facts in one script: every setting, every module type and its knobs, the app's two looks, the panel's parts and measures.
- fonts/, the app's own fonts, and Inter and JetBrains Mono for a look to name, with their licences (SIL Open Font License).
- panel.html, the panel as 0.32.0 lays it out, drawn with the kit: the short top bar with the Arp button, the navigation row right under it, the top card with the strip's tiles, the pinned row, the Play view, the editor (layer A, layer B's sources and filter, the Matrix tab) and the keys with the wheels, in Ice or Fresh. Open it to see the kit at work.
  - The navigation row: Layer A and Layer B ("+ Layer B" with one layer), Matrix, the Play | Editor pair, Controls and Keys, each with its light; the sound, Save and Revert at its right end. ?play=on or ?editor=on, ?controls= and ?keys= on or off; ?layer=B, ?tab=matrix and ?chain=master, ?chain=full (the fullest chain the app takes) or ?chain=one (one layer) open it there.
  - The Play view follows 0.32.0: the Arp lane on the first row, the Voices and the Chord on the second; upright switches, Plays (A, B, A+B) as the EG Target's three-stop switch, the round Learn lamp, the loops' upright captions, the Arp's and the Chord's › (?arp=on, ?euclid=on, ?chord=on). The Voices follow the layer picked in the navigation row.
- strip.js, the top card's strip as 0.32.0 draws it, for panel.html: a div.strip with data-a, data-b and data-master draws its tiles, one width for all, 34 to 140, in three steps.
  - Since 0.29.0 the lanes' tags read Fx, Master fx and Mods, the Mods lane starts with its eye button (?modcard=hidden leaves the tile row alone), and the Matrix row's modulator is in the Mods yellow.
- panel-title.png, the title: the designer's own picture of the word, cut to the word with a small margin.
  - The kit draws the panel only: not the sound browser, Preferences, Save sound, the knob's box or the other boxes and dialogs. Their shapes are in WP41 (`../../interface-packages/WP41-screens-around-the-panel.md`); the kit's `cs-menu` is the menus' shape.
- panel-looks.js and its two grain pictures, the looks panel.html names: the app's Ice and Fresh with the outside designer's sizes and drawing, which the app has followed since 0.14.0. ?look=panel-fresh opens panel.html in Fresh.
- make_facts_js.py, the lead's tool that writes facts.js.
- shot.py, screenshots of pages for AI agents (see Screenshots below).

The facts themselves are in ../facts/, generated from the code. The kit reads them and never changes them.

## Viewing a page

Double-click the page's .html file. It opens in the browser from disk, with no server and no tools.

A local server works too, if you have one: serve the prototyping folder and open the page under it.

A look written as a .json file needs that server. A look written as a .js file works both ways (see Looks below).

These additions to a page's address change what it shows:

- ?look=fresh draws it in another look, here the app's Fresh. Ice is the default.
- ?lid=open, ?layer=B, ?tab=matrix, or any other state the page's panel has, starts it in that state.
- ?describe=1 prints the kit's list of every control under the panel.
- ?clean=1 hides the box of problems.

The panel is 1280 pixels wide. View pages at 100 % browser zoom: the kit never scales anything.

## Screenshots

For an AI agent: python kit/shot.py PAGE.html, or a prototype folder for all its pages; Python's standard library and an installed Chrome or Edge, nothing else.
It runs the browser headless from file://, waits for the kit, and writes PAGE.png beside the page: 1280 wide, the page's full height.
--look fresh draws another look (PAGE-fresh.png); --state lid=open, --state layer=B or any other panel state starts it there (PAGE-open.png, PAGE-B.png).
--scale 2 gives a 2560-wide picture; --out DIR puts the pictures in DIR instead.
Set CS_BROWSER to a browser's path if shot.py does not find one; the kit writes the page's height into data-cs-height on the html element for it.

python kit/shot.py --all shoots every page at once: kit/panel.html and each prototype's pages (not the template), in Ice and in each look the page registers, at its start and at each value of each state its controls set.
The pictures are named PAGE-LOOK-STATE-VALUE.png, as index-mine-dark-tab-matrix.png; --out DIR puts them in a folder per page.
The kit writes what there is to shoot into data-cs-looks and data-cs-states on the html element.

## Starting a page

Copy the folder prototypes/_template to prototypes/&lt;yyyy-mm-dd&gt;-&lt;short-name&gt;/, for example prototypes/2026-12-20-wide-filters/, and open its index.html.

The template is the current panel with the lid open on layer A, and one changed card: VA 1 with two new controls.

A page starts like this:

    <!DOCTYPE html>
    <html lang="en">
    <head>
    <meta charset="utf-8">
    <title>Prototype: wider filter cards</title>
    <script src="../../kit/facts.js"></script>
    <script src="../../kit/kit.js"></script>
    <script src="look.js"></script>
    <style> body { margin: 0; background: #0b0f12; } </style>
    </head>
    <body>
    <cs-panel look="mine" lid="open" layer="A" tab="layer">
      ...
    </cs-panel>
    </body>
    </html>

facts.js goes before kit.js. The look's .js file goes after it.

The `<meta charset="utf-8">` line matters: the panel's words use ·, ▾, ° and the like.

Everything inside cs-panel is cs- elements, plus plain HTML where a design needs it.

## The checks

The kit checks a page as it draws it.

A problem shows twice:

- as a red ring around the element, its words in the element's tooltip
- in a box under the panel that lists them all

These are problems:

- an element name the kit does not know, with the nearest names it does know
- an attribute an element does not take, with the nearest ones it does
- a setting= that is not one of the engine's settings, with the nearest ids
- a control with neither setting= nor new= (see Binding below)
- a shows= or hides= that matches nothing on the page
- a look that could not be read

The same list is in CS.problems() and in CS.describe().

A finished page has no box of problems.

## Binding a control to a setting

Every knob, fader, switch and read-out is either one of the engine's settings or a new one.

setting="id" binds it to a setting: the kit letters its name, unit, range and default from the facts.

    <cs-knob setting="pA.lfo1.rate"></cs-knob>

The ids are in ../facts/settings.json. In the browser's console, CS.settings("lfo1") lists the ids that hold "lfo1", and CS.setting("pA.lfo1.rate") shows one.

A card with type= and slot= binds its own knobs: see cs-card.

new="what it does" marks a control the engine does not have yet. Write in a sentence what it does.

    <cs-knob new="Drift: a slow random pitch wander per voice" name="Drift" unit="ct" min="0" max="25" value="6"></cs-knob>

A new control takes its name, unit, min, max, default, value and choices from its own attributes.

part="name" marks something of the screen that is not a setting, such as a button or a tab. ../facts/parts.json holds the deleted C++ panel's names and is no longer written; the page's own names are its `part=` attributes in `src/screen/page-play/`.

A control with none of the three gets a red ring.

## Values

A bound control shows its setting's default until the page gives it a value.

- value="0.85" a value in the setting's own range and unit (Level 0 to 1 is 85 %, Cutoff in Hz, a choice by its words: value="Saw")
- norm="0.4" a place on the knob's travel instead, 0 to 1
- text="A = B" letters the value differently, the place left as it is

The kit letters values as the panel does: kHz from 1000 Hz, s from 1000 ms, %, ct, dB, st, °.

A setting whose letters the facts do not give, such as Reverb's Size in seconds, takes text= or the card's "(text)" form: values="Size=0.88 (3.5 s)".

A knob turns by dragging up and down, Shift for fine steps, the mouse wheel, and double-click back to its default.

## States and clicks

The panel's attributes are its states: lid="open", layer="A", tab="layer", and any others a page invents, such as arp="off" or menu="shut".

An element with when= shows only while its states hold:

- when="lid:open" while the lid is open
- when="lid:open tab:layer" while both hold
- when="layer:A|B" while either holds
- when="arp:!on" while arp is anything but on
- when="arp" while arp is set and is not off or false
- when="arp:off or euclid:off" while either side holds

Any element takes these click attributes:

- toggles="lid" switches a state between its two values: lid between closed and open, anything else between off and on
- toggles="size:small|medium|large" steps through the values given
- sets="tab:matrix layer:B" sets states; a cs-tab with sets= shows chosen while they hold
- shows="#my-menu" opens a menu under the element, or shows and hides any other element by its id
- hides="#my-box" hides an element
- grows and shrinks step a card through folded, normal and all; empty means the card the element is in, grows="#vca" another one
- idle-when="sync:On" dims the element, as idle= does, while those states hold
- follows="play:on" shows a button chosen while those states hold (the view switch: toggles="play:on|off" follows="play:on")

look is a state as well: sets="look:dark", or a cs-switch with state="look", redraws the panel in that registered look.

An example walk, each line a click:

    <cs-button toggles="lid">Open the lid ▾</cs-button>
    <cs-tab sets="tab:layer layer:B">Layer B</cs-tab>
    <cs-tab sets="tab:matrix">Matrix</cs-tab>
    <cs-button shows="#pinned-menu">Pinned (4) ▾</cs-button>

The kit draws the cards' own clicks without attributes: the two arrows grow and shrink a card, a click on a card chooses it, its dot switches it off, a click on a lane's name tag folds its cards, a click on a chain chip chooses it, a pin's × frees its place.

A click on a menu row, on the page outside the menu, or Escape shuts an open menu and an opened card.

A page needs no script of its own for any of this.

CS.state() in the console shows the panel's states; CS.set("lid", "open") sets one.

Where the kit lacks a behaviour, a page may carry a small script of its own, inline or as a .js file in its folder loaded after kit.js. It may not reach the network or run text as code; the lead reads every one.

A page script may call these of the kit: CS.ready (a promise, kept once the panel is drawn), CS.state(), CS.set(key, value), CS.describe(), CS.problems(), CS.setting(id), CS.settings(filter), CS.types(kind), CS.elements() and CS.look(name, look).

## The elements

Every element below takes, besides its own attributes:

- when=, toggles=, sets=, shows=, hides=, grows=, shrinks=
- part=, new=, hint="words for the hint line"
- id, class, style, title, and data- attributes

Sizes are the panel's own: a page that writes no style gets the current panel's measures.

style= moves and sizes anything: style="width:420px", style="margin-left:12px".

### cs-panel

The window, 1280 wide, in one look. Its attributes are its states.

- look= the look's name: ice, fresh, or a registered look's name (see Looks); a .json file's name with a server
- lid, layer, tab, and any state the page invents
- controls, play, editor, keys: the 0.25.0 view switch's states, each on or off; a panel with editor= has no lid, and an old ?lid=, ?pinned= or ?keys= address is read as its nearest view

    <cs-panel look="ice" lid="closed" layer="A" tab="layer" arp="off"></cs-panel>
    <cs-panel look="panel-ice" layer="A" tab="layer" controls="on" play="off" editor="on" keys="on"></cs-panel>

### cs-topbar

The dark band at the top: the logo, the sound with ‹ ›, Save, Revert, the room, then Arp, the tempo, the voices and the CPU, undo, redo, Panic and Prefs.

- sound= the sound's name; edited adds "(edited)"
- room= the words after Revert
- tempo= ("120.0"), voices= ("14/16 voices"), cpu= ("CPU 18%")
- arp lights the Arp button
- items= picks and orders the items: logo prev sound next save revert room arp tempo voices cpu undo redo panic prefs, and the 0.25.0 ones: history (undo and redo joined, the designer's arrows), arplamp (the Arp button with its lamp, lit while the state arp is on), load (the voices and the CPU as one reading), gear (the preferences as his gear); "|" is the spring
- title= the logo's words as HTML; a look's title image takes its place (see Looks)
- children go before Arp
- sounds="Blanket Pad|Glass Keys|Night Bass" a list for the ‹ › arrows to step through

    <cs-topbar sound="Blanket Pad" edited room="Bedroom · Pad · Stack" items="logo prev sound next revert room arp tempo voices panic prefs"></cs-topbar>

### cs-face, cs-plate, cs-box, cs-row, cs-column

cs-face is the face under the top bar, that holds the strip, the tabs and the lanes.

cs-plate is a flat plate in the strip's colour. cs-box is a card's plate, for a design's own boxes.

cs-plate variant="inset" is the designer's plate set into a card, 5 in, its children in a row 8 apart: the bar's three groups.

Joined buttons go in a span with class="cs-seg", 1 apart with no rounding between them.

cs-row and cs-column lay their children out in a row or a column, 8 apart.

### cs-top-strip

The two plates under the top bar: the chain and the scope, then Always and the faders. Its children are two cs-plate.

### cs-chain

The signal chain, one line a layer, written as text.

- a= layer A, b= layer B, master= the master effects
- ">" an arrow; "+" or a combine word (Sync, Ring, FM, AM, Live, "FM>") between two sources
- "Type:detail" letters a detail under the type: "Ladder:LP24"
- "*" after a chip chooses it; "Type@0.4" sets its level bar
- an empty b= draws "+ Add a source"
- chip-w= and pitch= size and space the chips; x=, row-a=, row-b= place them
- detail="inline" letters "Ladder · LP24" on one line
- one-layer draws a single line
- fill="572" lays each line out as a row of chips that fills that width, each chip with the word or arrow before it
- a numbered type ("VA 1") is the type with its number on the chip

    <cs-chain a="VA:Saw + VA:Saw > Ladder:LP24 > Amp > LoFi > Reverb" b="VA:Sine > Amp" master="LoFi > Reverb"></cs-chain>

variant="line" is the 0.25.0 chain on the top card, as the designer draws it:

- each row its letter first, chips 42 high, the rows 10 apart, every chip one width
- his chevron between chips; "+" between two plain sources; his pink flag with the mode's word between two linked ones ("VA 1 FM VA 2")
- a click on a plus or a flag opens the editor on that layer and lights the pair's block (cs-combine slot="A.G2")
- master= puts the master effects after a bracket that joins both rows, in columns of two, then a chevron into the scope; no master effects, nothing after the rows
- the chips share the row alike, at most 131 wide, narrowing as chips and master columns come; below 70 the links narrow from 20 to 14; a narrow chip letters its name, then three letters
- at the fullest, 13 chips and three master columns, the chain takes its 14 gap before the scope, so a chip keeps 32
- width= its width before the page is laid out (752 on the panel)

    <cs-chain variant="line" a="VA 1 FM VA 2 > Ladder:LP12 > Amp > LoFi" b="VA 1 + VA 2 > Ladder:LP24 > Amp > LoFi" master="Reverb > Delay"></cs-chain>

### cs-chip

A chain chip (cs-chain makes these) or a modulator tile.

- kind="mod" a modulator tile: shape= its little picture (lfo, env, flat, step, random), its name as text, hue= its colour
- kind="add" the dashed "+ Add modulator" tile
- chosen, off (greyed), level= its level bar
- hot letters its level bar in the look's barHot colour; the kit sets it above the look's chipHotLevel measure
- path=, view=, line-w= a tile's picture drawn from a path of the page's own (see cs-card)

    <cs-chip kind="mod" shape="lfo" chosen part="source.lfo1">LFO 1</cs-chip>

### cs-scope

The scope.

- stage= and who= the words above it ("Scope · A · Amp", "Newest voice")
- note= the words under it
- picture= draws a wave in its box instead of "Play a note": scope, lfo, wave, none
- box-h= its box's height
- picture="path" with path=, view=, line-w= a trace of the page's own; hue= its colour

    <cs-scope picture="scope" stage="Scope · Output" who="Latest voice" style="left:608px; top:12px"></cs-scope>

variant="lock" is the designer's 0.25.0 scope: the trace alone in a box 180 by 94, a padlock at its top left (a click locks or unlocks it; locked starts it locked), "Locked to" and stage= beside it while locked.
Since 0.29.0 locking pins the module it shows; its trace stays live.

### cs-always and cs-faders

cs-always is the Always group with its upright name tag; its children are knobs. name= changes the tag's words.

cs-faders holds the faders after a hair line.

### cs-fader

A fader: its track and thumb, a meter beside it, its name and value under it.

- setting= and the value attributes (see Values)
- level= the meter, 0 to 1
- variant="slim" a thin track filled to its value with a round thumb
- track-top=, track-h= the track's place and length
- variant="slim" with level= adds a thin meter beside the track; hue= the meter's colour

    <cs-fader setting="volumeA" name="Layer A" variant="slim" level="0.6"></cs-fader>

variant="lettered" is the designer's 0.25.0 fader with the old panel's ways (0.40.0), in a cs-faders variant="lettered": a groove filled to the value with four ticks, a dark cap with its letter (letter="A", "B", "Fx", "Vol"), the meter's glass window beside it (level=), the value under both. idle= pales its travel and value and keeps its meter as dark as ever (FX Mix with no master effect).
- over-share="0.25" with over-setting="masterBoost" and over= (0 to 1): the travel goes on past the setting's top for the boost, the top at 1 / (1 + share) with the strong tick, the other ticks its quarters; a drag fills the setting, then the boost. The fill turns amber only past the top, and the fader carries boost while it is (a state it sets itself).
- Its groove sits 6 inside the travel and its ticks and cap are placed in shares of it, so a page that sets the travel and window to `height: auto` gets it drawn at that height. It is drawn once; a new value moves the fill, boost, cap, meter and words in place.

### cs-slider

The designer's sideways slider (0.25.0): its name, a groove 64 long filled to the value (from the middle for a setting either side of zero), its ticks, a dark cap, the value after it.

- setting= and the value attributes (see Values)
- width= the value's room

    <cs-slider setting="part.detune" name="Detune" value="12.8" text="12.8 ct" width="46"></cs-slider>

### cs-knob

A knob, its name and value under it.

- setting= gives all three; name= changes its name
- the value attributes, and for a new knob unit=, min=, max=, default=, choices="Sine|Saw|Square", skew=
- size="small" the small knob without words; diameter= any size
- hue= its arc's colour: a section's name (source, filter, effect, envelope, amp, modulation, arp, seq) or a colour; by default its card's or lane's
- its dark track runs only where the coloured arc is not, 0.4 under an end of the arc that meets it, as the app draws it since 0.29.0
- idle="why" draws it dimmed, as the app draws a control that does nothing at present
- pin="3" wears pin 3's number on its cap
- moddot="macro2" a modulation dot under it in that colour
- span="2" takes two places of a card's row
- variant="always" draws it as the look's knobVariants.always (see Looks)
- bare leaves out its name and value
- render() makes its drawing once and again only when its look, size, variant, hue, pin, words, badge or dot change; a new value moves the arc and the pointer and letters the words in place, so a part a page adds into the knob stays until the drawing is made anew

    <cs-knob setting="pA.p1.p1" value="1690" pin="1"></cs-knob>

### cs-readout

A value in a dark well, dragged sideways (Balance, Detune, Spread), its name before it.

- setting=, the value attributes, width= the well's width
- bare draws the well alone, as a value pill
- nameless draws no name before the well, for a value that says what it is (a sample's name); the name stays in its hint; in a card its auto well at most --cs-card-field-places knob places (2.25: every factory sample name but the three longest fits whole)
- width="auto" fits the well to its words, up to --cs-readout-max (120); a longer text is cut there with an ellipsis, the whole in its hint
- given less room than that (a large view's cell), the well gives way and the name stays whole
- in a card's row it takes its whole width, name and well (room()), and new words of another width place the row again
- in a card's row its well sits on the knobs' and switches' middle line (--cs-control-mid)

    <cs-readout setting="part.detune" name="Detune" value="12.8"></cs-readout>

### cs-amount

A modulation amount: a short bar that fills left or right from its middle, the destination and the signed amount under it.

- setting= (a Matrix row's amount, such as pA.mod1.amount), name= the destination, value= from -1 to 1, width=

    <cs-amount setting="pA.mod1.amount" name="VA 2 Detune" value="0.12"></cs-amount>

### cs-switch

A switch, in one of four forms.

- plain: a lamp and its words (On, Hold); on lights it; a click switches it
- variant="pair": its options side by side, the chosen one lit: options="A|B" value="A", or state="layer" to set and follow a panel state
- variant="pill": an upright pill of two or three positions with its name and value under it, as a knob's: options="On|Off" or "Cutoff|Pitch|Pitch 2", or state="arp" to set and follow a panel state
- variant="lamp": the Play view's round Learn button, a lamp with its name under it; on lights it blue and blinking, idle dims it; line="19" draws the line from the lamp to the knob it serves

A bound switch takes its options from its setting's choices. labels="Light|Dark" letters a pair's or a pill's options differently from their values. shorts="Ping|Spectr." gives a pill's options short forms, each shown only where its whole words do not fit its column or the value line.

    <cs-switch variant="lamp" setting="chord.learn" line="19">Learn</cs-switch>
    <cs-switch variant="pair" state="layer" options="A|B"></cs-switch>
    <cs-switch variant="pill" setting="pA.lfo1.sync"></cs-switch>
    <cs-switch variant="pill" setting="arpEnabled" name="Arp" state="arp" options="on|off" labels="On|Off"></cs-switch>

### cs-button

A flat button, its words as text.

- variant="ink" the filled one, "dashed" a dashed outline, "dark" the top bar's
- small, dim, chosen

    <cs-button part="pinned" shows="#pinned-menu">Pinned (4) ▾</cs-button>

### cs-tab and cs-tabrow

cs-tab is a tab. With sets= it shows chosen while those states hold. tag="Solo" adds a little tag after its name.

cs-tabrow is the row under the top strip with the lid open: tabs, read-outs, switches, buttons. A `<span class="cs-spring"></span>` pushes what follows to the right.

    <cs-tabrow>
      <cs-tab sets="tab:layer layer:A">Layer A</cs-tab>
      <cs-tab sets="tab:matrix">Matrix</cs-tab>
      <span class="cs-spring"></span>
      <cs-button toggles="lid">Close the lid ▴</cs-button>
    </cs-tabrow>

### cs-pinned and cs-pin

cs-pinned is the Pinned strip: its name tag and eight cs-pin. variant="slots" sets each pin on a flat plate of its own. name= changes the tag's words. variant="row" is 0.25.0's pinned row: no name tag, the eight places on one card, 6 apart.

cs-pin is one of the eight places.

- n= its number, 1 to 8
- kind="pin" a pinned setting: setting=, its tag the setting's place ("A · Ladder") in its section's colour, section=; the tag letters the module's short name, as the app does: "A · Ladder" reads "A · Ldr", "A · Reverb" "A · Rev"
- kind="macro" a macro: name=, colour= ("macro2"), tag="Macro · 2 settings", a drag handle at its bottom right
- kind="default" one of the defaults that fill 5 to 8: Glide, Brightness, Space, Volume, with a dashed Default tag
- kind="free" an empty place: a dashed ring with its number
- tag= the tag's words, name= the name's
- number="cap" letters its number on the knob's cap instead of at its corner
- closable adds a × to unpin it, at the place's top right, 3 from its edges (the app has it on every filled place, macros too)
- idle dims it
- a look's knobVariants.pin draws the pins' knobs

    <cs-pinned variant="slots">
      <cs-pin n="1" kind="pin" setting="pA.p1.p1" name="Cutoff" tag="A · Ladder" section="filter" number="cap" closable value="1690"></cs-pin>
      <cs-pin n="4" kind="free" number="cap"></cs-pin>
    </cs-pinned>

### cs-lanes and cs-closed

cs-lanes holds the lanes with the lid open, in rows 8 apart. cs-closed holds the lid closed's row of lanes.

### cs-lane

A section of cards with its upright name tag.

- kind= sources, filters, effects, master, ampenv, filterenv, modulation (the lid open's); sounds, arp, voices, chord (the lid closed's)
- any other kind with section= takes that section's colours: section="filter"
- name= the tag's words; by default the app's: Sources, Filters, Fx, Master fx, Amp env, Filter env, Mods
- idle greys the tag; the kit greys it by itself while no card in the lane is on, as the app does

A click on the tag folds every card in the lane, or unfolds them when all are folded.

    <cs-lane kind="modulation" name="Layer A modulation"> ... </cs-lane>

### cs-card

One slot: a source, a filter, an effect, an envelope, or a design's own card.
It is never narrower than its whole name; only a name past the look's cardNameMax (180) is cut with an ellipsis.

Where it is and what it is:

- type= the module type, as in ../facts/modules.json: "VA", "Ladder", "Reverb"; "Amp EG" and "EG" are the envelope cards. CS.types("source") lists them.
- slot= its place, which binds its knobs to that slot's settings: "A.G1" (source 1 of layer A), "A.P1" (filter 1), "A.I1" (effect 1), "M.F1" (master effect 1), "A.AMP" (the amp envelope), "A.EG" (the filter envelope); pA.g1 works too
- kind= source, filter, effect or envelope, when the type does not say it
- name= the name on the card; by default the type, numbered ("VA 1", "VA 2"); sub= small words after it ("Env 1"), sub="" none

Its size:

- size= folded, normal or all
- folded, as the app since 0.29.0: its on/off button, its name across the head line cut at its right edge, its picture full size and "Open ›" under it; no knobs, no arrows; as wide as the picture with its left margin either side (68 on the panel)
- knobs= how many controls it shows at normal size
- width=, height= a fixed size; folded-w= its folded width

Its values: values="Shape=Saw; Level=0.85; Size=0.88 (3.5 s)", by the knobs' names; words in brackets are the value's letters.

Its controls: without control children the card makes its knobs from the facts, in the panel's order. With children it lays out its own, left to right:

- cs-knob, cs-switch variant="pill", cs-amount, cs-readout
- cs-sep, a hair line between groups
- pitch= the distance between them (54 by default), knob-x= and knob-y= where they start
- rows= and row-step= lay them out in rows; across= how many to a row

Its picture, drawn from its values (an envelope from its Attack, Decay, Sustain and Release, a wave from its Shape):

- picture= wave, noise, fm, wavetable, sample, lowpass, shaper, comb, crusher, env, lofi, reverb, delay, chorus, compressor, eq, pump, grain, pitch, stutter, lfo, flat, scope, arp, keys, none
- picture-w=, picture-h=, picture-x=, picture-y= its size and place
- hue= its colour, and the knobs' arcs
- path="M4 34 L10 8 L40 8" with view="56 40" (the path's box) and line-w= draws the picture from a path of the page's own, stretched to the picture's box; repaint() draws it anew only when the path, box or line changed, not at each control's move

Its head and foot:

- children with slot="head" go in its head, after the name; slot="under" under its picture, the column as wide as its widest button's words and the controls moved along by what it takes past the picture (render() again after changing a button's words)
- fold-button adds "‹ Fold" under its picture, which folds the card and unfolds it again; folded, every card that folds shows it as "Open ›"; unfold-button= its words while folded
- fold="picture" is how every card folds now; old pages may still write it
- arrows="two" the app's bigger and smaller arrows at its right edge, "one" a single › after a hair line, "none"; arrow="›" the single arrow's sign
- more="side" makes the single arrow open its other controls in a panel beside the card instead of growing it; more-note="+4 more" words at the panel's end; more-x=, more-pitch=, more-pad=, more-note-w= place them
- nodot, nofold, noclose, nochoose leave out its dot, its folding, its ×, its choosing; the × sits 12 from the right edge and 2.5 from the top
- menu="#id" opens that menu from its name

Its states:

- off its dot is off and it is dimmed
- idle dims its dials, as a card that does nothing at present
- chosen the card in hand
- hidden-mod: a macro or a modulator drives one of its settings; folded, the card shows one 6 dot in the middle of its on/off button, in the button's outline colour (the value, as "macro2", no longer colours it)
- grows-left grows to the left (envelope cards do so by themselves)

The bigger arrow grows a card from folded to normal to all its settings; the smaller shrinks it.

    <cs-card type="VA" slot="A.G1" knobs="5" values="Shape=Saw; Level=0.85"></cs-card>

    <cs-card type="EG" slot="A.EG" arrows="one" fold-button picture-h="52">
      <cs-knob setting="pA.env2.attack"></cs-knob>
      <cs-knob setting="pA.env2.decay"></cs-knob>
      <cs-knob new="EG int: the envelope's amount on its target" name="EG int" unit="%" min="-100" max="100" value="20"></cs-knob>
      <cs-switch variant="pill" new="Target: what the envelope moves" name="Target" options="Cutoff|Pitch|Pitch 2" value="Cutoff"></cs-switch>
    </cs-card>

A design's own settings card, such as a modulator's, is a cs-card with a name= and its controls as children.

### cs-sep

A hair line between groups of a card's controls. width= the room it takes; line= where in it the line runs, from its left.

### cs-combine

The block between two source cards: its on/off dot, its mode, the Amount knob.

- slot= the second source ("A.G2"); on; mode= Ring, Sync, FM and the like; setting= its Amount
- variant="strip" draws it as a narrow tinted card with the knob, its value and a dark foot with the mode and an arrow ("FM →")
- width=, hue=
- modes="FM|Ring|Sync" a click on the mode steps through them; mode="+" draws a narrow block with a + alone

    <cs-combine slot="A.G2" variant="strip" mode="FM" on></cs-combine>

### cs-add

The dashed + that ends a group. words="+ Add a master effect" makes it a wide one; width= any width.

### cs-modchips and cs-modpanel

cs-modchips is the modulation lane's row of tiles (cs-chip kind="mod").

It starts with the Mods eye button (part mods.eye, the app's MCP name; modrow.fold is its old name), a square as high as a tile, the tiles 6 after it.
A click hides or shows the chosen modulator's card through the panel's state modcard, shown or hidden: an open eye with a small arrow up while the card shows, the eye struck through with the arrow down while it is hidden.
Hidden, only the tile row stays in the lane; a tile with sets= ("mod:velocity") chooses without showing the card. noeye leaves the button out.

cs-modpanel is the app's modulator panel under the tiles.

- source= its name, moves= what it moves ("1 destination in Layer A"), note= a sentence
- shape= or wave= its picture; hue=
- picture-w=, picture-h=, picture-x=, picture-y=, knob-x=, pitch= place its parts
- its knobs as children, cs-sep between groups

### cs-picture

A picture on its own: an arp's pattern, the chord's keys, a wave.

- kind= any of the card pictures; hue=; lit="0 4 7" lights keys 0 to 13; foot= words under it
- its size from its style's width and height

    <cs-picture kind="keys" lit="0 4 7" style="width:136px; height:38px"></cs-picture>

### cs-menu and cs-item

cs-menu is a floating menu, shut until an element with shows="#its-id" opens it under that element.

- head= its first, grey line
- cs-item rows and `<hr>` lines
- fixed keeps it where the page put it
- it stays inside the window: over its opener where there is more room above, scrolling inside itself where neither side holds it

cs-item is a row of a menu or of the sound list.

- key= its right-hand words: a shortcut, a target, a range
- chosen, dim, heading (a grey group head); a menu with a chosen row gives every row a tick column, so the words start on one line
- in a list: mark= ("A"), tags= ("VA A+B", one tag a word); a click lights it

A menu of cards or of targets is a cs-menu whose rows are the card types or the settings.

    <cs-menu id="pinned-menu" head="Pinned: what the lid closed shows">
      <cs-item key="1–4">Macros</cs-item>
      <cs-item key="5–8">Defaults</cs-item>
      <hr>
      <cs-item>Pin a setting…</cs-item>
    </cs-menu>

### cs-list and cs-search

cs-list is the sound list's dark well; its rows are cs-item.

cs-search is the search field; its words are the placeholder.

### cs-hint

The hint line under the panel. The kit writes into it what is under the pointer, with the setting's name and value.

- text= its resting words
- right= its right-hand words ("▾ Hide the keys" by default, which toggles the state keys); right-hidden= the words while the keys are hidden; right-hint= and right-hidden-hint= the hint each shows

### cs-keys

The keyboard: five octaves from C2 unless told otherwise, the pitch and mod wheels. The app since 0.25.1 shows the designer's 48 white keys from C1 to A7, 108 to 1264, as panel.html draws them (whites="48" from="1").
The wheels are drawn as the app's 0.25.0 draws them, a dark well 22 by 56 with a light handle, at 32 and 75; the keys sit on their own bed from keys-x to keys-right, which takes the look's keys ground, corner and overflow.

- octaves=, from= (2, for C2; 1 for C1)
- lit="C4 E4 G4" lights keys
- wheels="none" leaves the wheels out
- keys-x=, keys-right= the keys' left and right edges
- whites=52 how many white keys, instead of whole octaves

### cs-block

A sketch's labelled block: a plain plate at true size standing in for a part not drawn yet ([../sketches/README.md](../sketches/README.md)).

- name= its words, note= a line under them, size shows its measured size
- kind= card (the default), well, plate, lane or free
- w=, h= a token's name (knob-large, cs-lane-height) or a CSS length; a name with no token is a problem

## Looks

A look is every colour, font and measure of a design. The kit's styles use nothing else: each is a --cs- property the look sets.

ice and fresh are the app's first two looks, read from the facts.

palette-looks.js registers four more (0.42.0): panel-graphite, panel-studio, panel-ember and panel-prism.
Each is a palette of named roles that one function, tokens(), turns into a whole look: every colour of the facts' list, the section colours with an arc colour on a pale plate where it differs, the panel looks' colour styles, the knob caps, and the tokens the page's own styles read (navButton, navLampOn, pickedInk, chosenInk, wheelNameInk, lampIdleName, arpOnPlate, boost, lookStripShadow, lookAddEdge, and since 0.43.0 hueWordsCap and hueWordsFloor, the oklch lightness a hue's words are kept within to read at 4.5:1, and wellOffInk, a missing row's words on a well).
A look must give all of them: a colour left out falls back to Ice's or Fresh's.
The sizes and drawing are Ice's for a light look and Fresh's for a dark one.
Its knob arcs must stand apart from both the track and the plate, the plain ones too (plainArc), and its section hues apart under a red-green colour-blind view.

A look of your own is a .js file beside your page that registers it by name:

    (window.CS_LOOKS = window.CS_LOOKS || {})["mine"] = {
      extends: "ice",
      light: true,
      colours: { panel: "#cdd8de", ink: "#1f2a31" },
      sectionColours: { source: "#ff3d7a" },
      styles: { stripShadow: "2px 2px 4px rgba(0,0,0,.35)" },
      knobStyle: { },
      images: { lane: "patternLight.png", title: "title.png" }
    };

The page includes it after kit.js and names it: `<cs-panel look="mine">`.

CS.look("mine", {...}) registers a look as well.

A look written as a .json file (look="mine.json") is read only from a server; from disk it cannot be.

A design with a light and a dark look writes two files of one design, look-light.js and look-dark.js, the dark one often extends="mine-light" with its own colours. ?look=mine-dark switches the page to it.

The template's look.js is a copy of Ice to start from.

These are a look's parts:

- extends= another look's name: the look starts from it and changes only what it gives
- light true or false: whether it is a light look; the kit picks its knob style and its shadows by it
- colours: the app's named colours, each a --cs- property: panel is --cs-panel, plateEdge is --cs-plate-edge. Ice's list is in ../facts/looks.json, the deleted panel's last, no longer written; the ones the kit uses most are desk (behind the window), panel (the face), strip (the plates and lane grounds), plate (cards), ink, dim, well, wellInk, hair, track, button, buttonInk, tabOn, tabOnInk, topInk, topButton, whiteKeyTop, blackKey, macro1 to macro8
- sectionColours: each section's colours. A colour alone is its tag's and its arcs' colour; an object gives tag (the name tag), arc (the knobs' arcs), well (on a dark well), ground (the lane's fill) and image (the lane's pattern). The sections are source, filter, effect, envelope, amp, modulation, arp, chord, seq, voices, always, pinned, sounds
  - since 0.29.0 the Mods take the facts' modulation yellow (laneModulationHue), the Arp and the Chord keep the light blue of the colour arp, and seq (the step sequencer, Chaos and Drift) is the lime seqHue on wells and seqOnPlate on a pale card
- styles: the drawing the colours do not say, each a --cs- property:
  - cardShadow, floatShadow (menus and opened cards), buttonShadow
  - stripShadow, the name tags' shadow
  - dotShadow, a glow round dots and lamps: "0 0 6px currentColor"
  - screenFill, the pictures' dark screens
  - stripMode, "fill" a filled name tag or "words" coloured words on the lane
  - labelFill, the plain tags' fill; pinnedGround, the Pinned strip's
  - idleOpacity and offOpacity, how far idle and off controls dim (0.4)
  - patternOpacity and patternBlend, how a lane's pattern lies over its ground (1 and normal; multiply, overlay, screen)
  - fontLabel, fontLabelBold, fontTitle, fontBody, fontMono, fontMonoBold: a font family for that role
  - idleWhole true dims an idle knob whole, its words with it
  - pinTag "hue" letters the pins' tags in their section's colour; chipRing "hue" rings a chosen chain chip in its own colour
  - addEdgeLine "hair" draws the add slots' dashed outlines half a pixel thin, with dashes half as long
  - cardDotEdge and dotRing, the rings of the cards' and the combine's dots; screenDrawShift moves a card picture's drawing back onto a bordered screen ("-1px -1px")
  - the finer parts, each a --cs- property with the old drawing as its default; the names say the part:
    - the top bar: topbarRadius, panelRadius, title (titleFont, titleSize, titleWeight, titleSpacing, titleInk, titleMargin, titleTransform, titleFill, titleFillInk, titleShadow, titleFilter; with a title image titleWidth, titleHeight, titleImageSize, titleImageAt, titleImageMargin), topControlHeight, topGap, topSquareWidth, topWideWidth, topPrefsWidth, soundWidth, tempoWidth, topRead and topUnit words, facePad
    - 0.25.0's parts: insetShadow (the inset plates), groove, grooveFill, grooveLip, grooveShade, grooveTick, grooveZero (the faders' and sliders' grooves), capFillDark, faderCapEdge, faderCapInk, capLift (their caps; the fader names keep them apart from the knobs' capEdge and capInk in the facts), chainMark, chainPlus, chainBarFill (the line chain), lampOn, lampOff (the Arp lamp), buttonDimInk (Save and Revert while nothing is edited), playPill, playPillRing, playPillInk (the Play lanes' head switches, as the app draws them)

    - buttons and tabs: buttonHeight, weightButton, fontButton, small (smallHeight, smallFill, smallFont, smallSize, smallWeight, smallShadow), tabPad
    - the chain and tiles: chain (chainFont, chainEntryGap, chainJoinGap, chainWordSize), chipName and chipBar parts, barHot, tile (tileWidth, tileHeight, tileRadius, tileBorder, tileInk, tileChosenRing, tileName and tilePic parts), tileAdd parts
    - knobs, faders and pills: knobNameY, knobValueY, fontKnobName, weightKnobName, fader (faderWidth, faderTrack, faderTrackFill, faderThumbShadow, faderMeterX, faderMeterW, faderMeterRadius), fadersLine parts, pill (pillFill, pillFont, pillWeight, pillLine, pillOnInk, pillOffInk, pillOffOpacity, pillShadow), readout (readoutH, readoutPad, readoutRadius, readoutSize, readoutMark), amountBarY and amountTick parts
    - cards: cardDotX, cardDotY, cardGap, cardName (X, Y, Min, Align, NodotX), weightCardName, fontCardName, screenBorder, arrowFont, arrowSize, arrowWeight, offArc, offName, sep (sepTop, sepH, sepLine), moreGround, moreShadow, combine parts (combineOffFill, combineDotX, combineKnobY, combineValueY, combineFoot parts, combineArrowFont and combineArrowWeight for the strip's arrow, and the like)
    - lanes and pins: labelInset, labelRadius, laneStripGap, modulationGap, add (addEdge, addFont, addInk, addSize, addWeight, addWordsSize), pin (pinHeight, pinKnob, pinText, pinTag, pinName, pinValue, pinNo and pinPlus parts, pinCloseRight, pinCloseTop)
    - the hint and keys: hint (hintPad, hintInk, hintSize, hintWeight, hintRightFont, hintRightWeight), keysGap, keysBelow, keysRadius, keysTop, whiteKeyH, blackKeyH, keyRadius
- measures: any of the panel's measures by name, in pixels: cardBase, gap, laneHeight and the like (the facts' measures, and --cs- properties of kit.css)
  - the kit also reads these by name: cardPictureX, cardPictureY, cardPictureW, cardPictureH, cardUnderGap, cardKnobX, cardKnobY, cardTail, cardSide; cardMoreX, cardMorePitch, cardMorePad, cardMoreNoteGap; pill2Height, pill3Height, pillInset, pillDot, pillDotX; faderThumbSize, faderNameGap, faderValueGap; tilePictureW, tilePictureH; chipHotLevel; whiteKeyGap, blackKeyWidth
  - a measure's name must not be a colour's: it becomes a --cs- property of the same name
- knobStyle: the knob's drawing
  - ring, cap, pointerFrom, pointerTo, pointerWidth as shares of its size; sweep its travel in degrees
  - capFill and capShadow, CSS fills and shadows for the cap; the kit draws the cap inside the knob's own SVG from them (since 28 December), so capFill is a colour or a linear-gradient (any other fill keeps an HTML cap) and the ring lies over the cap's outer shadow
  - track and pointer, colour names for the track and the pointer
  - capImage, a picture for the cap
- knobVariants: knobs drawn another way, each by name, over the knobStyle: { always: { diameter: 40.91, cap: 0.75, nameGap: 22, valueGap: 38 } }. A cs-knob takes one with variant="always"; the one named pin draws the Pinned strip's knobs. Besides the knobStyle's parts a variant takes diameter, pinSize, pinFontSize, nameGap and valueGap.
- images: pictures, each a --cs-img- property, drawn at their own size and tiled, never scaled:
  - title, the logo, in place of the word COOLSYNTH
  - lane, a pattern under every lane; lanePinned, under the Pinned strip
  - panel, strip, plate, card, button

Pictures and fonts of a look sit in the page's own folder, named from the look's file: images: { lane: "patternLight.png" }.

A picture is drawn at its pixel size, one picture pixel to one panel pixel. A pattern drawn at twice the size for a sharp screen looks twice as coarse: draw patterns at the panel's size.

A font of your own: put the file in your folder, add a @font-face rule in the page's style, and name its family in styles.

The kit's own faces can be named one at a time as well: "CS Inter Medium", "CS Archivo ExtraBold", "CS JetBrains Mono Regular", "CS Inter SemiBold". Asked for a heavier weight than the face has, the browser thickens it.

## The fonts

The kit loads the app's fonts from kit/fonts, as the facts list them: since 0.13.0 Inter, JetBrains Mono and Archivo ExtraBold for the title, under the SIL Open Font License. The fonts of the looks before it (Archivo Medium, Semi Condensed and Condensed, IBM Plex Mono) stay there for older pages.

kit/fonts also holds Inter and JetBrains Mono, under the same licence. A look names them as "CS Inter" (one variable file, every weight from 100 to 900) and "CS JetBrains Mono" (400, 500, 600 and 700): fontLabel: '"CS Inter", sans-serif'. They load only on a page whose look names them.

When a font cannot be loaded, the kit falls back to these, in order:

- the labels: Arial Narrow, Roboto Condensed, Segoe UI, Arial
- the titles and other words: Segoe UI, Roboto, Helvetica Neue, Arial
- the values: Consolas, Cascadia Mono, Menlo, DejaVu Sans Mono

A page in a fallback font is wider or narrower than the panel: check that the kit's fonts are beside kit.js.

## True size

The panel is 1280 pixels wide; its height follows the views shown, 994 in the app with Controls, Editor and Keys (the start page lists them all).

panel.html draws the designer's own sizes, and since 0.25.1 the app takes them: 994 at that view, 932 with the keys hidden (his keys add 62, 56 high and 6 under the hint line). The app puts the view switch's buttons on the whole pixels nearest his (1031, 1101, 1149, 1205; his 1030.86, 1101.03, 1148.63, 1204.88).

The kit draws at that size and never scales: one CSS pixel is one panel pixel.

A design is drawn at that size too. View and capture it at 100 % zoom; a picture of it at twice the size is a screenshot at a device scale of 2, not a larger drawing.

## What a page must not do

- link or load anything from an outside address: no web fonts, no libraries, no pictures from the web
- fetch anything except from its own folder, kit/ and facts/
- carry more script than the small behaviours the kit lacks: the kit's attributes do the clicks first
- use eval or anything like it, in a page or in its scripts
- keep anything in the browser's storage: cookies, local storage and the like

A page that keeps to these opens the same from disk and from a server, and the lead can read all of it.

## CS.describe(): what the lead reads

CS.describe() returns every control and part of the page as a list. ?describe=1 prints it under the panel.

Each entry gives:

- element: the element's name
- setting, new or part: what it is
- label: its place and name, as "A · VA 1 · Level"
- state: its value and its place on its travel, its size, chosen, off, idle, its when= and its clicks
- bounds: [left, top, width, height] in page pixels

An entry with a problem carries it; problems of the whole page, such as a look not read, end the list. An entry marked unbound is a control with no setting=, new= or part=.

## For the lead: the facts

facts.js holds ../facts/*.json in one script, so a page works from disk, where a browser does not let a page read files.

Run make_facts_js.py after the facts change, that is after the facts worker regenerates ../facts:

    python docs/design/prototyping/kit/make_facts_js.py

It needs Python 3 alone. The designer never runs it.

A page served from a server can leave facts.js out: the kit then reads ../facts/*.json, and falls back to facts.js beside kit.js.
