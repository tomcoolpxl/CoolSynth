# WP38: the four picked changes

The first half of 0.12.0 as built: four changes the owner picked from the layout draft's question pages (D544, D547).
- The VA card's order (Q4 B), the master effects in their own lane (Q7 B), Mode, Voices, Glide and Bend on the closed lid only (Q5 C), and the Arp narrow when off and six knobs when on (Q6 B).
- No engine change, no parameter, no format change. The DAW's parameter list is v0.11.2's: the same ids, names and order.
- The second half of 0.12.0, the cards' edge and the x, is WP39 (`WP39-side-column.md`).

## The VA card's order

A VA card shows Shape, Semitone, Fine and Octave; the rest follow as Level, Pan, Unison, Detune, then Pulse Width, Spread, Mix, Phase Rand, Sub and Key Track.
- The order lives in `mainKnobs` (MainKnobs.h): VA's line has a `then` list after its four; no other type has one.
- The opened card, a controller's pages and the CLAP's remote pages read the same order, eight a page.
- Cost to the player: a controller's page 2 of a VA card holds other settings than before; a learned control stays on its setting.

## The master effects' lane

The layer's effects lane runs from 40 to 910 (870 for its cards); the master effects' lane sits under Filter env, from 946 to 1260 (314).
- Each lane is fitted by the effects' rule on its own: knobs shrink first, then the card touched longest ago folds.
- With five or six master effects even folded cards (58) do not fit: the folded cards share what is left, 46 or 45 each.
- The Master effects strip is the lane's own, 22 wide; it goes grey when none of the master effects is on.
- Cost to the player: a master effect shows fewer knobs than in the shared lane of 0.11.2. With two master effects the lane folds the one touched longest ago and the other shows one knob.

## Voices on the closed lid

The tab row no longer has Mode, Voices, Glide and Bend; Own arp stays after the hair line.
- The closed lid has a Voices lane between Arp and Chord, 244 wide (830 to 1074), its card 216: "Voices" in bold 12 and an A | B switch in its head, the four knobs 54 apart from the card's x 27 on the Arp's upper knob line.
- A | B chooses the layer the four set. read_screen names them `closed.voices.mode`, `.voices`, `.glide`, `.bend`, `.layerA`, `.layerB`.
- The strip is the closed lid's 16-wide inside label, as Arp and Chord have, not the open lid's 22.
- Cost to the player: changing a layer's Mode or Glide needs the lid closed.

## The Arp on the closed lid

Off, the Arp lane is 120 wide (702 to 822) with its Off switch alone; the Sounds lane takes the room.
On, it is 400 wide (422 to 822): its switches, the pattern screen 188 by 141 (16 steps of 11), and six knobs in two rows of three from the card's x 224.
- The six: Rate, Pattern, Octaves; Gate, Ratchet, Chance.
- Its edge has the cards' two arrows (WP39): the bigger opens the whole Arp raised over the lanes, 638 by 184 from 180 to 818, all fourteen knobs in two rows of seven; the smaller, Escape or a click outside closes it. The lid opening or the arp going off closes it too.
- Hidden knobs take no MCP value: the server says to click `closed.arp.grow`.
- Cost to the player: Swing, Accent and the Euclidean settings are one click away.

The six were picked by counting the factory sounds whose arp moves each setting from its start, over 209 sounds, 12 with the arp on:

| Setting | Sounds |
|---|---|
| Rate | 5 |
| Pattern | 7 |
| Octaves | 9 |
| Gate | 5 |
| Swing | 0 |
| Ratchet | 2 |
| Ratchet Chance | 2 |
| Chance | 6 |
| Accent Every | 1 |
| Accent Amount | 1 |
| Rhythm | 1 |
| Pulses | 1 |
| Steps | 0 |
| Rotation | 0 |

- Ratchet beat Ratchet Chance on the tie by panel order. The layers' own arps give the same six.

## Choices made

- The Voices strip is the closed lid's 16-wide label, so the three lanes share one look.
- The opened Arp is 638 wide and ends on the card's right (818), reaching left over Sounds.
- The arp's knobs are hidden while it is off, and the MCP refuses them then.
- The opened Arp closes when the lid opens or the arp goes off, so it never stays raised over a lane that changed.
- The master lane's folded cards narrow to 46 or 45 with five or six effects, rather than running past 1260.
