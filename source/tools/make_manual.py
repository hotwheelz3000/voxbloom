"""Generates docs/VoxBloom_Manual.pdf.  Usage: python3 make_manual.py <repo root> <ui screenshot png>"""
import sys, os, re
from reportlab.lib.pagesizes import letter
from reportlab.lib import colors
from reportlab.lib.units import inch
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Image, Table,
                                TableStyle, PageBreak, KeepTogether, NextPageTemplate)

root, shot = sys.argv[1], sys.argv[2]
PINK, CYAN, ORANGE, LIME, VIOLET = (colors.HexColor(c) for c in ("#E0359A", "#2FB8DD", "#F07A2C", "#7DBA1E", "#7B5CF0"))
INK, DIM, NIGHT = colors.HexColor("#1B1236"), colors.HexColor("#5E5580"), colors.HexColor("#140D2C")

body = ParagraphStyle("b", fontName="Helvetica", fontSize=10.5, leading=15, textColor=INK, spaceAfter=7)
small = ParagraphStyle("s", parent=body, fontSize=9, leading=12.5, textColor=DIM)
h1 = ParagraphStyle("h1", fontName="Helvetica-Bold", fontSize=22, leading=27, textColor=PINK, spaceBefore=4, spaceAfter=10)
h2 = ParagraphStyle("h2", fontName="Helvetica-Bold", fontSize=14, leading=18, textColor=VIOLET, spaceBefore=12, spaceAfter=6)
bul = ParagraphStyle("bl", parent=body, leftIndent=14, bulletIndent=2, spaceAfter=3)
cell = ParagraphStyle("c", parent=body, fontSize=9.5, leading=12.5, spaceAfter=0)
cellb = ParagraphStyle("cb", parent=cell, fontName="Helvetica-Bold")

# presets from source (single source of truth)
src = open(os.path.join(root, "source/src/Presets.h")).read()
rows = re.findall(r'\{\s*"([^"]+)",\s*"([^"]+)",\s*([^}]*)\}', src)
modes = dict(bass=["Low 80", "Mid 160", "High 320"], treb=["Bite 3k", "Air 8k", "Silk 12k"], comp=["Push", "Spank", "Roll"],
             dbl=["Tight", "Wide"], rev=["Room", "Plate", "Hall"], dly=["Slap", "1/8", "1/4", "Dot 1/8"])

def onpage(c, doc):
    c.saveState()
    c.setFillColor(PINK); c.rect(0, letter[1] - 6, letter[0] / 2, 6, stroke=0, fill=1)
    c.setFillColor(CYAN); c.rect(letter[0] / 2, letter[1] - 6, letter[0] / 2, 6, stroke=0, fill=1)
    c.setFont("Helvetica", 8.5); c.setFillColor(DIM)
    c.drawString(0.8 * inch, 0.5 * inch, "VoxBloom 1.0 User Manual")
    c.drawRightString(letter[0] - 0.8 * inch, 0.5 * inch, str(doc.page))
    c.restoreState()

def cover(c, doc):
    c.saveState()
    c.setFillColor(NIGHT); c.rect(0, 0, *letter, stroke=0, fill=1)
    for col, x, y, r in ((PINK, 90, 720, 260), (CYAN, 540, 120, 300), (ORANGE, 600, 760, 170)):
        for i in range(30, 0, -1):
            c.setFillColor(col); c.setFillAlpha(0.012); c.circle(x, y, r * i / 30, stroke=0, fill=1)
    c.setFillAlpha(1)
    c.drawImage(os.path.join(root, "assets/icons/VoxBloom_1024.png"), letter[0] / 2 - 120, 430, 240, 240, mask="auto")
    c.setFillColor(colors.white); c.setFont("Helvetica-Bold", 46); c.drawCentredString(letter[0] / 2, 360, "VoxBloom")
    c.setFillColor(colors.HexColor("#A99CC9")); c.setFont("Helvetica", 15)
    c.drawCentredString(letter[0] / 2, 330, "Vocal Chain Plug-in  ·  User Manual")
    c.setFont("Helvetica", 11); c.drawCentredString(letter[0] / 2, 300, "Version 1.0  ·  macOS AU / VST3 / Desktop App")
    c.setFont("Helvetica", 9); c.drawCentredString(letter[0] / 2, 60, "Hotwheelz Audio")
    c.restoreState()

doc = BaseDocTemplate(os.path.join(root, "docs/VoxBloom_Manual.pdf"), pagesize=letter, title="VoxBloom User Manual",
                      author="Hotwheelz Audio", leftMargin=0.8 * inch, rightMargin=0.8 * inch, topMargin=0.8 * inch, bottomMargin=0.8 * inch)
frame = Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")
doc.addPageTemplates([PageTemplate("cover", frames=[frame], onPage=cover), PageTemplate("main", frames=[frame], onPage=onpage)])

def tbl(data, widths, head=PINK):
    t = Table(data, colWidths=widths, repeatRows=1)
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, 0), head), ("TEXTCOLOR", (0, 0), (-1, 0), colors.white),
                           ("FONTNAME", (0, 0), (-1, 0), "Helvetica-Bold"), ("FONTSIZE", (0, 0), (-1, -1), 9),
                           ("ROWBACKGROUNDS", (0, 1), (-1, -1), [colors.white, colors.HexColor("#F4F0FF")]),
                           ("VALIGN", (0, 0), (-1, -1), "TOP"), ("GRID", (0, 0), (-1, -1), 0.25, colors.HexColor("#D9D2EE")),
                           ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 4)]))
    return t

P = lambda t, s=body: Paragraph(t, s)
B = lambda t: Paragraph(t, bul, bulletText="•")
s = [NextPageTemplate("main"), PageBreak()]

s += [P("Welcome", h1),
      P("VoxBloom is a one-window vocal chain. Instead of stacking six plug-ins, you shape a vocal with ten big vertical faders, "
        "grouped by job: <b>Tone</b>, <b>Dynamics</b>, <b>Width</b>, <b>Space</b> and <b>Output</b>. Every control has a tooltip, "
        "so hover over anything to see what it does."),
      Image(shot, width=doc.width, height=doc.width * 0.6), Spacer(1, 8),
      P("Signal flow", h2),
      P("Input &gt; Bass/Treble shelves &gt; Compressor &gt; De-esser &gt; Doubler &gt; (Delay send + Reverb send) &gt; Mix &gt; Output. "
        "The delay and reverb are parallel sends, so the dry vocal always stays solid and up front. With every effect fader at 0 "
        "and Mix at 100%, VoxBloom passes audio through unchanged.")]

s += [P("Installing on macOS", h2),
      B("Download <b>VoxBloom-1.0.0-macOS.pkg</b> from the release page."),
      B("This build isn't notarized, so the first time you open it, <b>right-click the .pkg &gt; Open &gt; Open</b>. "
        "If macOS still blocks it, go to <b>System Settings &gt; Privacy &amp; Security</b> and click <b>Open Anyway</b>."),
      B("Click <b>Customize</b> to pick the parts you want: AU (Logic, GarageBand), VST3 (Ableton, FL Studio, Reaper, Cubase), "
        "and the VoxBloom desktop app."),
      B("Open your DAW and rescan plug-ins. VoxBloom appears under <b>Hotwheelz Audio</b>."),
      P("Installed locations: /Library/Audio/Plug-Ins/Components/VoxBloom.component, /Library/Audio/Plug-Ins/VST3/VoxBloom.vst3, "
        "/Applications/VoxBloom.app. Builds are Universal (Apple Silicon and Intel), macOS 10.13 or newer.", small),
      P("Manual install (zip)", h2),
      P("Unzip <b>VoxBloom-1.0.0-macOS-bundles.zip</b>, copy the bundles to the folders above, then run this in Terminal to clear the "
        "download quarantine flag:"),
      P("<font face='Courier'>xattr -dr com.apple.quarantine ~/Downloads/VoxBloom.*  /Library/Audio/Plug-Ins/*/VoxBloom.*</font>", small)]

s += [Spacer(1, 14), P("The controls", h1)]
groups = [
 ("TONE", ORANGE, [("Bass", "-12 to +12 dB", "Low-end shelf. Pull down to clear mud and proximity boom, push up for warmth and chest.",
                    "Low 80 Hz (rumble/boom) · Mid 160 Hz (body) · High 320 Hz (boxiness/mud)"),
                   ("Treble", "-12 to +12 dB", "High-end shelf. Push up for clarity and air, pull down to tame harshness.",
                    "Bite 3 kHz (presence) · Air 8 kHz (sheen) · Silk 12 kHz (breathy top)")]),
 ("DYNAMICS", PINK, [("Compress", "0 to 10", "One-knob compressor. Higher values lower the threshold, raise the ratio and add auto make-up gain, "
                      "so the vocal sits forward and steady. The GR meter shows gain reduction.",
                      "Push (fast, aggressive) · Spank (punchy) · Roll (slow, smooth leveling)"),
                     ("De-Ess", "0 to 10", "Tames harsh S, T and SH sounds with a dynamic high shelf that dips only while sibilance spikes. "
                      "The DS meter shows how much it's cutting.", "—")]),
 ("WIDTH", LIME, [("Doubler", "0 to 10", "Two subtly detuned, delayed copies of the vocal, panned left and right, for a thicker, wider sound. "
                   "Lows stay in the center.", "Tight (close, natural) · Wide (bigger spread)")]),
 ("SPACE", CYAN, [("Reverb", "0 to 10", "Reverb send. High-passed at about 220 Hz so it never muddies the low end.",
                   "Room (short, natural) · Plate (bright, smooth) · Hall (long, lush)"),
                  ("Delay", "0 to 10", "Echo send, synced to your DAW tempo (120 BPM in the desktop app). Repeats are filtered "
                   "so they sit behind the vocal.", "Slap (95 ms) · 1/8 (ping-pong) · 1/4 · Dot 1/8 (ping-pong)")]),
 ("OUTPUT", VIOLET, [("Input", "-18 to +18 dB", "Input gain (sensitivity). More input level means more compression and de-essing.", "—"),
                     ("Mix", "0 to 100%", "Blend of untouched signal (0%) and the full chain (100%). Lower it for parallel processing.", "—"),
                     ("Output", "-18 to +12 dB", "Final level. Use it to level-match against bypass so you judge the sound, not the volume.", "—")]),
]
for name, col, items in groups:
    data = [[P("<b>Fader</b>", cell), P("<b>Range</b>", cell), P("<b>What it does</b>", cell), P("<b>Mode menu</b>", cell)]]
    data[0] = ["Fader", "Range", "What it does", "Mode menu"]
    for f, r, d, m in items:
        data.append([P(f, cellb), P(r, cell), P(d, cell), P(m, cell)])
    s.append(KeepTogether([P(name, ParagraphStyle("g", parent=h2, textColor=col)), tbl(data, [0.9 * inch, 0.95 * inch, 2.85 * inch, 2.2 * inch], col)]))

s += [P("Meters", h2),
      B("<b>GR</b>: compressor gain reduction, 0 to -18 dB (grows downward)."),
      B("<b>DS</b>: de-esser reduction on the top band."),
      B("<b>IN / OUT</b>: peak level in dBFS. Keep OUT out of the red at the top.")]

s += [PageBreak(), P("Working with VoxBloom", h1),
      P("Fader handling", h2),
      B("<b>Double-click</b> a fader to reset it to its default."),
      B("Hold <b>Cmd</b> while dragging for fine adjustments. You can also click a value box and type a number."),
      B("Bass, Treble, Input and Output fill from the center (0 dB); the others fill from the bottom."),
      P("Resizing", h2),
      P("Drag the grip in the bottom-right corner. The window scales from 70% to 200% and keeps its shape. "
        "Everything is drawn as vectors, so it stays sharp on Retina screens. Your DAW session remembers the size."),
      P("Presets", h2),
      B("Choose from the preset menu, or step through presets with the <b>&lt;</b> and <b>&gt;</b> buttons."),
      B("<b>Save</b> stores your settings as a user preset. User presets appear under <b>USER</b> in the menu and are kept in "
        "~/Library/Audio/Presets/Hotwheelz Audio/VoxBloom/ as .vbpreset files you can back up or share."),
      B("Factory presets also show up in your DAW's own program/preset list."),
      P("A/B compare", h2),
      P("Click <b>A</b> or <b>B</b> to switch between two complete settings slots. Each slot remembers its own settings. "
        "<b>A&gt;B</b> copies the current slot into the other one so you can tweak from the same starting point."),
      P("Desktop app", h2),
      P("VoxBloom.app runs the same chain on your microphone without a DAW. Open <b>Options &gt; Audio/MIDI Settings</b> to "
        "pick your input and output devices. Use headphones to avoid feedback. The first launch asks for microphone permission.")]

s += [P("Quick recipes", h2),
      tbl([["Goal", "Try this"],
           [P("Vocal buried in the beat", cell), P("Compress 6–8 on Spank, Treble +3 on Bite, Bass -2 on High.", cell)],
           [P("Harsh, spitty S sounds", cell), P("De-Ess 5–7. If it lisps, back off, or lower Treble.", cell)],
           [P("Thin, small vocal", cell), P("Doubler 4–6 on Tight, Bass +1.5 on Mid, Plate reverb 3–4.", cell)],
           [P("Rap ad-libs that pop", cell), P("Doubler on Wide, Delay 6 on Dot 1/8, Bass -4 on High.", cell)],
           [P("Parallel 'glue'", cell), P("Compress 9 on Push, then Mix 40–60%.", cell)]], [2.0 * inch, 4.9 * inch], CYAN)]

s += [PageBreak(), P("Factory presets", h1),
      P("All 20 presets, with their settings. Fader values are 0–10 unless shown in dB.", small)]
data = [["#", "Preset", "Type", "Bass", "Treble", "Comp", "De-Ess", "Dbl", "Reverb", "Delay"]]
for i, (n, cat, rest) in enumerate(rows, 1):
    v = [x.strip().rstrip("f") for x in rest.split(",")]
    f = lambda x: x if x.startswith("-") or x == "0.0" else "+" + x
    data.append([str(i), P(n.replace("&", "&amp;"), cellb), cat, f"{f(v[0])} {modes['bass'][int(v[1])]}", f"{f(v[2])} {modes['treb'][int(v[3])]}",
                 f"{v[4]} {modes['comp'][int(v[5])]}", v[6], f"{v[7]} {modes['dbl'][int(v[8])]}",
                 f"{v[9]} {modes['rev'][int(v[10])]}", f"{v[11]} {modes['dly'][int(v[12])]}"])
t = tbl(data, [0.25 * inch, 1.3 * inch, 0.68 * inch, 0.82 * inch, 0.78 * inch, 0.72 * inch, 0.45 * inch, 0.62 * inch, 0.68 * inch, 0.7 * inch], VIOLET)
t.setStyle(TableStyle([("FONTSIZE", (0, 0), (-1, -1), 7.6)]))
s += [t]

s += [P("Troubleshooting", h2),
      B("<b>Not showing up in Logic:</b> open Logic's Plug-in Manager and click Reset &amp; Rescan Selection. In Terminal, "
        "<font face='Courier'>auval -v aufx Vxbm Hwlz</font> should end with AU VALIDATION SUCCEEDED."),
      B("<b>\"VoxBloom can't be opened\":</b> right-click &gt; Open, or use Privacy &amp; Security &gt; Open Anyway (unsigned build)."),
      B("<b>No sound in the desktop app:</b> check the input device in Audio/MIDI Settings and microphone permission in "
        "System Settings &gt; Privacy &amp; Security &gt; Microphone."),
      B("<b>Delay timing is off in the desktop app:</b> it uses 120 BPM. In a DAW it follows the session tempo."),
      P("Specifications", h2),
      tbl([["Item", "Detail"], ["Formats", "AU, VST3, standalone app (macOS)"], ["Architecture", "Universal: arm64 + x86_64"],
           ["Channels", "Mono to Mono, Mono to Stereo, Stereo to Stereo"], ["Latency", "0 samples"],
           ["Sample rates", "44.1–192 kHz"], ["Plug-in IDs", "Manufacturer Hwlz, Plug-in Vxbm"]], [1.6 * inch, 5.3 * inch], PINK),
      Spacer(1, 10),
      P("VoxBloom is an original design by Hotwheelz Audio. It isn't affiliated with or endorsed by any other plug-in maker. "
        "Built with JUCE. AU is a trademark of Apple Inc.; VST is a trademark of Steinberg Media Technologies GmbH.", small)]
doc.build(s)
print("wrote manual")
