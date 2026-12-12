# The 25 briefs as takes: what the user keeps

Four takes for each brief of `docs/research/sound-design-study.md`, heard on `build/sound-study/listen/briefs.html`.
The user names the takes they like; a take not named is not kept unless they say so later.
The kept ones go into the room "Atelier" (D421).

## Page 1, heard on 2026-12-04

- Lantern Choir (Pad)
  - Kept: Paper Lungs, Throat Singers, Bit Choir.
  - Not named: Lantern Choir.
- Tide Engine (Pad)
  - Kept: Tide Engine, Organ Tides, Three Currents.
  - Not named: Moon Wavetables.
- Tremolo Garden (Strings)
  - Kept, all four: Tremolo Garden, Mandola Haze, Looping Plectrum, Dulcimer Rain. "They're amazing."
- Rust Cathedral (Texture & FX)
  - Kept: Iron Choir.
  - Not named: Rust Cathedral, Foundry Drone, Wind Organ Ruin.
- Bending Bowls (Texture & FX)
  - Kept: Bending Bowls, Rolling Tines.
  - Not named: Tin Monastery, Bowl and Voice.

## Page 2, heard on 2026-12-04

- Tine Weather (Keys)
  - Kept: Tine Weather, Suitcase Circuit, Reed Bark.
  - Not named: Two-Touch Keys.
- Felt and Wire (Keys)
  - Kept: Hammered Grand ("I very much like"), Taped Grand.
  - Not named: Felt and Wire, Model Upright.
- Ember Clav (Keys)
  - Kept: Ember Clav, Comb Clav.
  - Not named: Chip Clav, FM Clavinet.
- Hollow Bloom (Pluck & Bell)
  - Kept: Hollow Bloom.
  - Not named: Bloom Cloud, Folded Fifth, Hollow Vowel.
- Bent Bells (Pluck & Bell)
  - Kept: Melting Carillon.
  - Not named: Bent Bells, Ring Bells, Struck Pipes.

## Page 3, heard on 2026-12-04

- Acid Fold (Bass)
  - Kept: SID Squelch.
  - Not named: Acid Fold, Looping Squelch, FM Acid.
- Thump Line (Bass)
  - Not named, none kept: Thump Line, Drop Growl, Comb Kick Bass, FM Thump.
- Pressure Reese (Bass)
  - Kept: Pressure Reese, Table Reese.
  - Open: Folded Reese. The user heard crackle in its phrase and asked for an investigation
    (`docs/research/crackle-investigation.md`); to hear again once the cause is fixed.
  - Not named: Chaos Reese.
- Wooden Rubber (Bass)
  - Kept: Slap String, Chip Bounce.
  - Not named: Wooden Rubber, Rubber Ladder.
- Glass Throat (Lead)
  - Kept, all four: Glass Throat, Table Singer, Two Mouths, Folded Voice.

## Page 4, heard on 2026-12-04

- Chip Choir Lead (Lead)
  - Kept: Chip Choir Lead, Arcade Choir, Game Boy Halo.
  - Not named: Bit Choir Lead.
- Pressure Sync (Lead)
  - Kept: Pressure Sync, FM Scream, Vowel Scream.
  - Not named: Folder Scream.
- Steam Whistle (Lead)
  - Kept: Comb Whistle, Vowel Whistle.
  - Not named: Steam Whistle, Ocarina Steam.
- Two Clocks (Arp & Sequence)
  - Kept: Mallet Clocks.
  - Not named: Two Clocks, Gate Clocks, Triplet Tremor.
- 808 Ghost Machine (Drums & Hits)
  - None kept. The user: "I don't like any of the drum and hits."
  - Dropped: 808 Ghost Machine, Tuned Ghosts, Bent Machine, Octave Ghosts.

## Page 5, heard on 2026-12-04

- Talking Chords (Arp & Sequence)
  - Kept: Table Talk, SID Talk.
  - Not named: Talking Chords, Chopped Speech.
- Cello Undertow (Strings)
  - Kept: Cello Undertow, Growl Undertow.
  - The user on Growl Undertow: "It's a bit too silent, the growl, though, but okay." Heard again as heard beside
    the growl 4 dB louder (`build/bank-fixes/listen/growl.html`): "Growl raised is good." It goes in raised.
  - Not named: Choir Undertow, Comb Undertow.
- Brass Engine (Brass & Winds)
  - Kept: Vowel Brass.
  - Not named: Brass Engine, Trumpet to FM, Trombone Cartridge.
- Ghost Piano (Keys)
  - Kept: Sympathetic Ghost.
  - Not named: Ghost Piano, Octave Echo Piano, Backward Ghost.
- Balafon Circuit (Pluck & Bell)
  - Kept: Cartridge Balafon, Folded Wood.
  - Not named: Balafon Circuit, Bent Balafon.

## The count

- Kept from the 100 takes: 48 (13, 9, 9, 9 and 8 from pages 1 to 5).
- Open: Folded Reese, until the click at a restarted note is fixed in the engine
  (`docs/research/crackle-investigation.md`).
- With the fourteen of the first round (D421) the room Atelier gets 62 sounds, 63 with Folded Reese.
- Since D435 and D436: Folded Reese is out, never named as kept, and Atelier went in with 62 sounds; fixes are accepted on measurement, with no hearing again.
- Flagged by the click detector among the kept ones, to hear again after the engine fix: Slap String, FM Scream,
  Chip Bounce.
- SID Squelch had a tick of its own at note starts with the Cutoff macro up (its filter envelope shut within one
  cycle of a low note). The user heard it as kept beside a fix and picked the fix:
  `env2 = attack=0.5 decay=180 sustain=0 release=60 decayCurve=0.3`. Note starts last longer and are brighter.
- Atelier is the bank's second room, after Workshop (D428).
