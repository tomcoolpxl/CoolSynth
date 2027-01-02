# CoolSynth reviewed as a professional player would use it

Written 2 January 2027, on the tree of release candidate 9. Nothing here is decided or built; it is a list to pick from.

## Why and how

A tester with a live rig found four gaps in candidate 7 that no check of ours had found: the pitch knobs took no modulator, the app played only to outputs 1/2, it had no MIDI channel, and Retrigger did nothing while Hold was on. All four are of one kind: a task every player knows from other synths, where CoolSynth either had no way or answered with silence. This review looks for more of that kind.

The method is to walk the tasks, not the screen: set the instrument up in a rig, call sounds up on stage, play with hands and feet, build and change a sound, record it in a DAW. At every step the question is what the player expects from the synths they know, and what CoolSynth answers. Each finding says how it was established: read in the code, seen on the stand-in page in a browser, or still to try in the running app. The app itself was not run and nothing was listened to.

As a test of the method: it does find the four known gaps. The modulation walk lists every knob that refuses a modulator, and Transpose and Fine were on that list before candidate 9. The set-up walk compares Preferences with what a standalone synth offers and misses the output pair and the MIDI channel at once. The "what does this switch do now" walk finds Retrigger under Hold, and the same walk finds the other silent cases below.

## What already serves a player well

These are worth keeping in view, since several are better than in the synths a tester will compare with.

- Lock through sound changes on any setting, shown in the sound browser's foot ("Locked: Cutoff, Glide"). Few synths have it, and it answers a real stage need.
- A latched arp that carries into the next sound, with one menu row to lock Arp and Hold.
- A knob that does nothing is dimmed and says why, with a click to wake it. This is the right idea; the findings below are the places it does not reach yet.
- The chain of tiles with the scope on any stage, and the readout of note, frequency and peak.
- Undo for everything, a load and a Revert included.
- The sound browser: three filters, search, stars, a phrase to pre-hear, Load into A or B, Cancel that puts everything back, and the keys still playable under it.
- Two layers with key and velocity ranges, split and fade, and an arp that plays A, B or both.
- Pinned knobs first in a DAW's list, and a tempo saved with a sound where wanted.
- Pitch amounts in semitones and cents, since candidate 9.

## Findings for playing live

### A program change reaches only the first 128 factory sounds

What the player does: sends a program change from the keyboard or a foot controller to call up the next sound of the set.

What happens: the app loads the factory sound with that number in the bank's order. A number past the bank's end says so. There is no bank select, so factory sounds 129 to 219 are out of reach, and the player's own sounds have no number at all. There is no list the player can order.

Established: read in the code (`SynthAudioProcessor.cpp`, `followProgramChange`; only the program change message is handled, controllers 0 and 32 are not).

Why it matters: this is the tester's class exactly. A live player's sounds are their own, in the order of the set. Every stage host and hardware synth has this: MainStage and Gig Performer are built around an ordered list of patches, and hardware has user banks.

A way: a set list in the sound browser, a fourth tab or a view of My sounds. The player drags sounds, their own and factory ones, into numbered places; program change N loads place N; bank select picks Set list, My sounds or the factory bank. The ‹ and › beside the sound's name step through the set list while one is active, which also gives a two-button foot controller a use.

### A sound change cuts everything that sounds

What the player does: holds the last chord of a verse and switches to the chorus sound.

What happens: every load ends the notes that play, the arps and the effects' tails, at once. The exception is a latched arp with Arp and Hold locked.

Established: read in the code (`SynthAudioProcessor.cpp`, the note-ending path of a load) and in the guide. How long a load takes, and whether a gap is heard, was not measured.

Why it matters: on stage the cut is heard by the audience. Stage hosts let the player choose: MainStage can silence the previous patch at once or let it ring, and hardware calls ringing out "spillover".

A way, in rising cost: let the master effects' tails ring through a load when the master effects stay the same; let held notes and tails of the old sound ring out under the new one for a few seconds, played by the old sound's voices; a Preferences choice between the two behaviours. The second is a real piece of engine work, since two sounds exist for a moment.

### No master tune and no transpose for the whole instrument

What the player does: tunes to a piano at 442 Hz, or plays the whole night a tone lower for a singer.

What happens: there is no tuning setting anywhere. Transpose and Fine exist per layer and are saved with the sound; locking both layers' Transpose through sound changes overrides sounds whose layers are transposed on purpose, such as a layer an octave up.

Established: read in the code (no such parameter or setting) and on the Preferences pages.

Why it matters: it is in every hardware synth's global page and in most standalone apps; without it the instrument cannot be used with acoustic instruments that are not at 440. Microtuning is a different and larger thing, already parked.

A way: Preferences, Playing: Tune (for example 430 to 450 Hz or ±50 cents) and Transpose (±12 semitones), outside the sound, applied on top of every sound, in the app and as two plugin settings saved with the project.

### Nothing on the screen shows that MIDI arrives or where the sound goes

What the player does: plugs in, plays, hears nothing, and looks at the screen to find out why.

What happens: there is no lamp for incoming MIDI. The on-screen keys move only for notes that pass the channel filter, so with the wrong channel chosen nothing moves and nothing says why. The meters show level but not on which outputs. This is what the tester met the day before he wrote: sound went to 1/2, his mixer listened on 15/16, and the screen looked healthy.

Established: read in the code and the builder's report for candidate 9 ("There is no MIDI activity lamp").

A way: a small MIDI lamp on the title bar beside the voices reading, lit for any message on any chosen input, with a hint that names the last message and its channel ("Note C3, channel 2, filtered: MIDI channel is 5"). Beside the Volume fader's reading, or in its hint, the outputs in use when they are not 1/2.

### Two things are called Hold

What the player does: presses Hold to keep a chord.

What happens: Hold on the hint line is a sustain pedal while the arp is off and the arp's own Hold while it is on; only the second is saved. The Arp lane has a Hold of its own as well. The tester's Retrigger trouble came from a Hold he did not know was lit, in small type at the foot.

Established: the guide and the screen.

A way: one meaning per name. The arp's is Latch, as most arps call it, and lives in the Arp lane only. The sustain on the foot is Hold or Sustain, and lights clearly, in the title bar's row beside Arp, where a player looks for what is on.

### Smaller points for the stage

- The sound's name is small for a stage. A performance view, or a large name on the Play view in place of the scope at a click, with the next sound's name beside it, is what stage hosts show.
- The velocity curve has three choices and no fixed velocity; there is no setting for how hard aftertouch must be pressed. Both differ a great deal between keyboards.
- The sustain pedal's polarity cannot be turned, and a half-pedal value counts as down from 64 up. Sostenuto (controller 66) and portamento on and off (65) are not read. Volume (7) and pan (10) are not read either; a player can learn them to the faders by hand, but a controller that sends 7 from its master fader does nothing out of the box.
- Key ranges and the split point read as numbers ("High key 59", "Split 64") where a player thinks "B3" and "E4", and there is no way to set them by playing the key. Seen on the screen; whether the hint names the note was not checked.
- 32 voices are shared by both layers. A two-layer pad with Unison and a long release reaches that soon. Whether Unison counts against the 32 was not checked.
- Expression is a modulation source that no factory sound uses (0 of 219), so an expression pedal does nothing unless the engine applies it to loudness by itself; the code smooths it per voice, and what it does there was not followed to the end. To try in the app.
- The mod wheel is routed in 82 of 219 factory sounds and aftertouch in 62. For the others the wheel's built-in path opens Voice LFO 1's depth; whether that is heard where LFO 1 moves nothing was not checked. A wheel that does nothing in a sound is the first thing a player notices.

## Findings for building a sound

### Many knobs still refuse every modulator, and say only that they do

What the player does: drags velocity onto Attack for a softer start on soft notes, a macro onto Release, an LFO onto another LFO's Rate, a macro onto Glide or Unison Detune.

What happens: the knob answers that it can't be modulated. From the code, a route can reach a source's and a filter's own knobs, a source's level, pan, mix amount and pitch, the layer's level, pan and pitch, the two Voice LFOs' Rate, Accent and Slide, all of an envelope's times together, and effect knobs. It cannot reach: one stage of an envelope (Attack, Decay, Sustain, Release), an envelope's amount, any LFO's Depth, Delay, Fade, Phase or Shape, a Layer LFO's Rate, anything of the Step Seq, the Random or the follower, anything of the arp or the chord (Gate, Swing, Chance, Strum), Glide, Voices, Unison's settings, Brightness, Space, the faders, and another route's amount other than through Scaled by. Macros use the same routes, so a macro cannot reach those either; a pinned knob can hold one such setting directly.

Established: read in the code (`ModRoutings.cpp`, `destinationOf`). The tester's video shows the refusals on the macros, filter Mode and the envelope knobs.

Why it matters: velocity to attack, key to decay and an LFO's rate from another modulator are in every modern matrix, and "a macro moves several settings" is the promise of the pinned knobs. The refusal reads as a fault, as Transpose did.

A way: the engine work is the larger part, per group. In order of how often players ask: the four stages of each envelope; the Layer LFOs' Rate and every LFO's Depth; Glide; the arp's Gate and Swing. Until then the refusal should say which neighbour can be moved ("Attack alone can't be modulated; Times moves all four"), as Octave now points to Semitone.

### The Matrix amount of one route cannot be moved, except by one source

Scaled by gives one modifier per route, which covers the wheel opening a vibrato. There is no second level. This is common practice and fine for 1.0; it is listed so that it is a choice.

### Stepping to another sound drops the edits without a word

What the player does: edits a sound, presses › to compare with the next one, presses ‹ to come back.

What happens: the edits are gone. Undo brings them back, but nothing says so; the tester lost his routing this way at the start of his video.

Established: the tester's video and the code (no question is asked on a load).

A way: no dialog, which would be wrong on stage. A line on the hint line after such a load, "Velour Stack's edits were dropped: Undo brings them back", and perhaps the Undo button lit for a few seconds.

### Smaller points for sound design

- The small lamp on a modulator's card and the dot that switches a module off look alike and mean different things. The guide has to explain that the lamp is no switch, which is the sign that the screen does not.
- Filters run in a row; there is no parallel routing and no routing per source. Known and parked.
- There is no way to compare an edit with the saved sound by ear at one click other than Revert and Undo, and no random or mutate. Neither is expected of every synth.
- My sounds can be saved, rated and deleted; whether they can be renamed or sorted into folders from the screen was not found. There is no filter for stars and no free tags. Known and parked in part.

## Findings for the studio

### The plugin sends no MIDI, so the arp, the chords and the strum cannot be recorded

What the player does: finds a good arp pattern and wants its notes on a track, to edit them or to play another instrument with them.

What happens: the plugin declares that it produces no MIDI. The app has no MIDI output either.

Established: read in the code (`producesMidi` is false).

Why it matters: Pigments and hardware workstations do this, and players ask for it of every synth with an arp. It is also the cheapest way to let the arp drive other gear on stage.

A way: the arp's and the chord's notes out of the plugin as MIDI, switched on in Preferences, and in the app a MIDI output to choose.

### One stereo output, no audio input

There are no separate outputs for the two layers, so a bass layer and a pad layer cannot get their own channel strips in a DAW or on a mixer, and no side-chain input for the envelope follower or for ducking. With an 18-channel interface on the tester's desk, layer A on one pair and layer B on another is the natural next question after candidate 9's pair chooser.

Established: read in the code (no extra buses).

### The app cannot record what is played

A standalone synth that can write its output to a file saves a player from opening a DAW to keep an idea. Not found in the code. Nice to have.

### Smaller points for the studio

- 1971 parameters reach the host. The order and names are careful, but a host's automation list of that length is hard to use beyond the first twelve. CLAP's remote pages help where a host shows them.
- A route's amount read "25 %" in a DAW's lane until candidate 9 and reads in st or ct for pitch now; a host may show the old text until it redraws. Parked.

## Findings on the screen itself

First impression: the eye goes to the scope on Play and to the coloured lane tabs on Synth. Both are right: the scope is the sound, and the lanes are the signal's order. The purpose is clear within seconds, and the chain of tiles at the top explains the whole instrument. This is a strong screen.

- Type is small. Values are about 10 px and labels 11 px at the window's full size, in grey on grey cards. At arm's length on a laptop on a stand this is hard to read, and the contrast of the dimmed states is lower still. Window size in Preferences helps only on a large screen.
- Much of what a player needs is behind a right-click with nothing on the screen that says so: Lock, MIDI learn, Pin, Modulate with, typing a value. The hint line would be the place to say "right-click for more" on a knob.
- The Play view's prime row is Brightness and Space, two sliders across the full width, while the sound's name and Save share the right third. For playing, the name is the most-read thing on the screen.
- Preferences puts the audio device behind a second step ("Audio and MIDI settings…", then Back), and Save sound and Reset sound at its foot, which are not preferences.
- On the stand-in page the Play view showed the pinned knobs twice, large and small, when first opened with its default sound; after a switch to Synth and back it showed them once. To check whether the app does this on its first start.
- The on-screen keys take the computer's keys by default (the Keys lamp is lit). In the app that is right; a typed value or a search takes the keys itself, which was not tried here.

## What was not checked

The running app, on any system; a DAW; any sound. How long a sound takes to load and whether a gap is heard. CPU under a two-layer sound with effects at a small buffer. What happens on stage when the audio device or the keyboard is unplugged and comes back. Whether the app's state survives a crash. The controller setups with real controllers. Every one of these is a test a player makes in the first week, and each needs the app and a person.

## A suggested order

For a player on stage, three things stand between CoolSynth and a gig: calling up their own sounds by program change or a set list, a master tune and transpose, and a sign of life for MIDI and the outputs. These are small against what they unlock, and none touches the sound. After that come sound changes that do not cut, which is real engine work, and MIDI out for the arp. The modulation targets are the largest piece and can come group by group, with better words on the refusals first. The screen points are a few days together and would be felt at once.

Sources for what others do: Apple's [MainStage guide](https://support.apple.com/en-sa/guide/mainstage/welcome) (patch lists, silencing or deferring a patch change, transpose and tuning per patch); Arturia's forum on [sending Pigments' arp and sequencer to MIDI out](https://forum.arturia.com/t/arp-or-seq-send-to-midiout/2971). Both were read as search summaries, not as whole pages. The rest is from the code and the screen as named with each finding.
