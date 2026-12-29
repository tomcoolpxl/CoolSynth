# -*- coding: utf-8 -*-
"""Draws the code map on the architecture page (docs/architecture.md): the program's parts by layer, whose code
each is (ours, JUCE, other outside code), the engine as its own repository, and the audio and message threads.

    python tools/site/build_code_map.py

writes docs/architecture/code-map.svg. The facts are the boxes below: edit them when the code moves.
"""
import os
from xml.sax.saxutils import escape

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "docs", "architecture", "code-map.svg")

W, H = 1400, 770
BG, FRAME, FRAME_LINE = "#10151B", "#141B23", "#2A3542"
TEXT, SOFT, DIM = "#E8EDF2", "#B4C0CB", "#8D9AA7"
COL = {"ours": "#B7ACFF", "juce": "#62D5C8", "other": "#F2BC5E", "out": "#8D9AA7"}
CHIP_BG = {"juce": "#0F302C", "other": "#34290F"}
AUDIO, MSG = "#FF93BC", "#7FB8FF"
FONT = "Segoe UI, system-ui, -apple-system, Helvetica, Arial, sans-serif"

svg = []
boxes = 0


def text(x, y, s, size=12, fill=SOFT, weight=400, anchor="start", spacing=None):
    ls = f' letter-spacing="{spacing}"' if spacing else ""
    svg.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
               f'text-anchor="{anchor}"{ls}>{escape(s)}</text>')


def width(s, size):
    return len(s) * size * 0.56


def frame(x, y, w, h, label, own=False):
    if own:  # the engine: its own repository, set apart
        svg.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="12" fill="#151A26" stroke="{COL["ours"]}" '
                   f'stroke-width="2" stroke-dasharray="8 5"/>')
    else:
        svg.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="10" fill="{FRAME}" stroke="{FRAME_LINE}"/>')
    # the label sits on the frame's top line, on the ground's colour
    svg.append(f'<rect x="{x + 10}" y="{y - 7}" width="{len(label) * 8.2 + 8:.0f}" height="14" fill="{BG}"/>')
    text(x + 14, y + 4, label, 10.5, TEXT if own else DIM, 700, spacing="0.8")


def chip(x, y, s, kind="juce"):
    w = len(s) * 6.4 + 14
    svg.append(f'<rect x="{x}" y="{y}" width="{w:.0f}" height="17" rx="8.5" fill="{CHIP_BG[kind]}" stroke="{COL[kind]}" '
               f'stroke-width="1"/>')
    text(x + 6, y + 12.5, s, 10.5, COL[kind], 500)
    return x + w + 6


def box(x, y, w, h, owner, name, sub=None, chips=()):
    """A part: its name, at most one short line under it, and the JUCE or outside pieces it uses as chips."""
    global boxes
    boxes += 1
    c = COL[owner]
    svg.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" fill="#1B232D" stroke="{c}" stroke-width="1.5"/>')
    inline = chips and not sub and h < 44  # a short box: its chips on the name's line
    text(x + 12, y + (h / 2 + 4.5 if inline or (not sub and not chips) else 19), name, 13, TEXT, 650)
    if sub:
        text(x + 12, y + 35, sub, 10.5, DIM)
    if inline:
        cx, cy = x + 12 + width(name, 13) * 1.05 + 10, y + (h - 17) / 2
    else:
        cx, cy = x + 12 + (width(sub, 10.5) + 10 if sub else 0), y + h - 22
    for s in chips:
        kind, s = s if isinstance(s, tuple) else ("juce", s)
        cx = chip(cx, cy, s, kind)
    end = max(x + 12 + width(name, 13) * 1.05, cx - 6)
    if end > x + w:
        print("too wide:", name)


def type_chips(x, y, w, names):
    cx, cy = x, y
    for s in names:
        cw = width(s, 10.5) + 14
        if cx + cw > x + w:
            cx, cy = x, cy + 22
        svg.append(f'<rect x="{cx}" y="{cy}" width="{cw:.0f}" height="18" rx="4" fill="#232D38" stroke="#3A4656"/>')
        text(cx + 7, cy + 13, s, 10.5, SOFT)
        cx += cw + 6


def arrow(points, color, dash=None, both=False, wide=2.2):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    pts = " ".join(f"{a},{b}" for a, b in points)
    svg.append(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{wide}" stroke-linejoin="round"{d}/>')

    def head(p, q):
        (x0, y0), (x1, y1) = p, q
        dx, dy = (x1 > x0) - (x1 < x0), (y1 > y0) - (y1 < y0)
        L, S = 8, 4
        bx, by = x1 - dx * L, y1 - dy * L
        svg.append(f'<polygon points="{x1},{y1} {bx - dy * S},{by + dx * S} {bx + dy * S},{by - dx * S}" fill="{color}"/>')

    head(points[-2], points[-1])
    if both:
        head(points[1], points[0])


# ------------------------------------------------------------------ title and legend
svg.append(f'<rect width="{W}" height="{H}" fill="{BG}"/>')
text(20, 36, "CoolSynth", 26, TEXT, 700)
text(150, 36, "code map", 18, SOFT)
text(20, 58, "Whose code each part is, and where the two threads run. The sound's signal flow is in engine-map.svg.", 12, DIM)
lx = 780
for i, (k, s) in enumerate([("ours", "ours"), ("juce", "JUCE"), ("other", "other outside code")]):
    x = lx + [0, 70, 142][i]
    svg.append(f'<rect x="{x}" y="{22}" width="14" height="14" rx="3" fill="#1B232D" stroke="{COL[k]}" stroke-width="2"/>')
    text(x + 20, 34, s, 12, TEXT, 500)
x = lx + 290
arrow([(x, 29), (x + 30, 29)], AUDIO)
text(x + 36, 34, "audio thread", 12, TEXT, 500)
x += 132
arrow([(x, 29), (x + 30, 29)], MSG)
text(x + 36, 34, "message thread", 12, TEXT, 500)
arrow([(lx + 290, 51), (lx + 320, 51)], DIM, "4 3", wide=1.5)
text(lx + 326, 55, "built into", 12, TEXT, 500)

# ------------------------------------------------------------------ left: host, formats, processor
frame(20, 70, 830, 56, "HOST")
box(36, 82, 200, 34, "out", "DAW")
box(590, 82, 244, 34, "ours", "Standalone app", chips=["audio_devices"])

frame(20, 140, 830, 66, "PLUGIN FORMATS")
box(36, 156, 150, 38, "juce", "VST3", chips=[("other", "VST3 SDK")])
box(200, 156, 110, 38, "juce", "AU", "Mac")
box(324, 156, 250, 38, "other", "CLAP", "clap-juce-extensions")
box(590, 156, 244, 38, "juce", "Standalone wrapper")

frame(20, 224, 830, 116, "PROCESSOR")
box(36, 238, 484, 40, "ours", "SynthAudioProcessor", chips=["AudioProcessor", "MidiBuffer"])
box(534, 238, 300, 40, "ours", "Live state")
box(36, 288, 190, 40, "ours", "Parameters", chips=["ValueTree"])
box(240, 288, 140, 40, "ours", "Presets")
box(394, 288, 140, 40, "ours", "MIDI", "controllers")

# ------------------------------------------------------------------ the engine, its own repository
frame(20, 366, 830, 382, "ENGINE   ·   coolsynth-engine, its own repository   ·   no GUI", own=True)
box(36, 396, 260, 46, "ours", "Engine core", "2 layers", chips=["AudioBuffer"])
box(310, 396, 160, 46, "ours", "Voices", "16 shared")
box(484, 396, 176, 46, "ours", "Flight recorder")
box(674, 396, 160, 46, "ours", "Live tap")
box(36, 456, 400, 96, "ours", "Generators", "10 types")
type_chips(48, 498, 380, ["VA", "Noise", "FM2", "FM4", "Wavetable", "String", "Modal", "Sample", "Grain", "Chip"])
box(450, 456, 384, 96, "ours", "Processors", "8 types")
type_chips(462, 498, 364, ["Ladder", "Diode", "SVF", "Comb", "Formant", "Folder", "Crusher", "Drive"])
box(36, 566, 260, 46, "ours", "Modulation", "LFOs · envelopes · matrix")
box(310, 566, 250, 46, "ours", "Arp and chord")
box(574, 566, 260, 46, "ours", "Beat sync", "own target")
box(36, 626, 400, 46, "ours", "Effects", "16 types", chips=["FFT", "FilterDesign"])
box(450, 626, 384, 46, "ours", "Master", "6 slots · clipper")
box(36, 686, 260, 46, "ours", "Samples", chips=["audio_formats"])
box(310, 686, 250, 46, "ours", "Wavetables", chips=["FFT"])
box(574, 686, 260, 46, "other", "Instruments", "VSCO 2 · CC0")

# ------------------------------------------------------------------ right: screen, interface, MCP, tests
frame(880, 70, 500, 190, "SCREEN")
box(896, 96, 468, 44, "ours", "Web editor", chips=["WebBrowserComponent"])
box(896, 150, 220, 40, "ours", "Page", "HTML · CSS · JS")
box(1130, 150, 234, 40, "other", "Web view", "WebView2 · WebKit")
box(896, 204, 220, 40, "ours", "Link bridge")
box(1130, 204, 234, 40, "ours", "Kit", chips=[("other", "fonts")])

frame(880, 280, 500, 90, "INTERFACE MODEL")
box(896, 306, 230, 40, "ours", "Interface model", "cards · menus")
box(1140, 306, 224, 40, "ours", "Controllers", "MiniLab 3 · any MIDI")

frame(880, 390, 500, 72, "MCP")
box(896, 414, 468, 36, "ours", "MCP server", chips=["StreamingSocket"])

frame(880, 482, 500, 200, "TESTS AND TOOLS")
box(896, 508, 226, 40, "ours", "Engine tests", "engine alone")
box(1138, 508, 226, 40, "ours", "App tests", chips=["UnitTest"])
box(896, 566, 226, 40, "ours", "Screen host", "VST3 hosted")
box(1138, 566, 226, 40, "ours", "Renderer", "preset to WAV")
box(896, 624, 226, 40, "ours", "Normalizer", "loudness")
box(1138, 624, 226, 40, "ours", "Pack library", "instruments")

# ------------------------------------------------------------------ the audio thread
arrow([(170, 116), (170, 154)], AUDIO)
arrow([(225, 116), (225, 154)], AUDIO)
arrow([(236, 99), (449, 99), (449, 154)], AUDIO)
arrow([(727, 116), (727, 154)], AUDIO)
arrow([(170, 194), (170, 236)], AUDIO)
arrow([(225, 194), (225, 236)], AUDIO)
arrow([(449, 194), (449, 236)], AUDIO)
arrow([(727, 194), (727, 214), (500, 214), (500, 236)], AUDIO)
arrow([(36, 258), (28, 258), (28, 419), (34, 419)], AUDIO)
arrow([(754, 396), (754, 280)], AUDIO, "6 4")          # the live tap, written each block

# ------------------------------------------------------------------ the message thread
arrow([(834, 258), (866, 258), (866, 224), (894, 224)], MSG)  # the newest record, once a frame
arrow([(1006, 190), (1006, 204)], MSG, both=True)
arrow([(1006, 246), (1006, 304)], MSG, both=True)
arrow([(894, 326), (858, 326), (858, 352), (131, 352), (131, 330)], MSG)
arrow([(1006, 412), (1006, 348)], MSG, "2 3")
arrow([(850, 600), (878, 600)], DIM, "4 3", wide=1.5)

doc = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" font-family="{FONT}" '
       f'role="img" aria-label="CoolSynth code map: the host, the plugin formats, the processor, the engine as its own '
       f'repository, the screen, the interface model, the MCP server and the tests and tools, coloured by whose code '
       f'each part is, with the audio and message threads as arrows."><title>CoolSynth code map</title>\n'
       + "\n".join(svg) + "\n</svg>\n")
with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write(doc)
print(f"wrote {OUT}: {boxes} boxes, {W} x {H}")
