"""Generates docs/BeatBloom_Manual.pdf.  Usage: python3 make_manual.py <repo root> <ui screenshot png>"""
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
modes = dict(low=["50", "80", "120"], high=["Snap", "Air", "Sheen"], comp=["Glue", "Smash", "Pump"],
             sat=["Tape", "Tube", "Crunch"], room=["Room", "Plate", "Hall"])

def onpage(c, doc):
    c.saveState()
    c.setFillColor(PINK); c.rect(0, letter[1] - 6, letter[0] / 2, 6, stroke=0, fill=1)
    c.setFillColor(CYAN); c.rect(letter[0] / 2, letter[1] - 6, letter[0] / 2, 6, stroke=0, fill=1)
    c.setFont("Helvetica", 8.5); c.setFillColor(DIM)
    c.drawString(0.8 * inch, 0.5 * inch, "BeatBloom 1.0 User Manual")
    c.drawRightString(letter[0] - 0.8 * inch, 0.5 * inch, str(doc.page))
    c.restoreState()

def cover(c, doc):
    c.saveState()
    c.setFillColor(NIGHT); c.rect(0, 0, *letter, stroke=0, fill=1)
    for col, x, y, r in ((PINK, 90, 720, 260), (CYAN, 540, 120, 300), (ORANGE, 600, 760, 170)):
        for i in range(30, 0, -1):
            c.setFillColor(col); c.setFillAlpha(0.012); c.circle(x, y, r * i / 30, stroke=0, fill=1)
    c.setFillAlpha(1)
    c.drawImage(os.path.join(root, "assets/icons/BeatBloom_1024.png"), letter[0] / 2 - 120, 430, 240, 240, mask="auto")
    c.setFillColor(colors.white); c.setFont("Helvetica-Bold", 46); c.drawCentredString(letter[0] / 2, 360, "BeatBloom")
    c.setFillColor(colors.HexColor("#A99CC9")); c.setFont("Helvetica", 15)
    c.drawCentredString(letter[0] / 2, 330, "Beat Chain Plug-in  ·  User Manual")
    c.setFont("Helvetica", 11); c.drawCentredString(letter[0] / 2, 300, "Version 1.0  ·  macOS AU / VST3 / Desktop App")
    c.setFont("Helvetica", 9); c.drawCentredString(letter[0] / 2, 60, "Hotwheelz Audio")
    c.restoreState()

doc = BaseDocTemplate(os.path.join(root, "docs/BeatBloom_Manual.pdf"), pagesize=letter, title="BeatBloom User Manual",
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
      P("BeatBloom is a one-window beat chain for drum buses, loops, 808s and full beats. Instead of stacking six plug-ins, "
        "you shape the beat with ten big vertical faders grouped by job: <b>Tone</b>, <b>Punch</b>, <b>Color</b>, <b>Space</b> and "
        "<b>Output</b>, plus a soft clipper. Every control has a tooltip, so hover over anything to see what it does."),
      Image(shot, width=doc.width, height=doc.width * 0.6), Spacer(1, 8),
      P("Signal flow", h2),
      P("Input &gt; Low/High shelves &gt; Transient shaper &gt; Compressor &gt; Saturation &gt; Width &gt; (Room send) &gt; Mix &gt; "
        "Output &gt; Clip. The room is a parallel send that's high-passed, so the kick and 808 stay dry. With every effect fader "
        "at 0, Width at 100%, Mix at 100% and Clip off, BeatBloom passes audio through unchanged.")]

s += [P("Installing on macOS", h2),
      B("Download <b>BeatBloom-1.0.0-macOS.pkg</b> from the release page."),
      B("This build isn't notarized, so the first time you open it, <b>right-click the .pkg &gt; Open &gt; Open</b>. "
        "If macOS still blocks it, go to <b>System Settings &gt; Privacy &amp; Security</b> and click <b>Open Anyway</b>."),
      B("Click <b>Customize</b> to pick the parts you want: AU (Logic, GarageBand), VST3 (Ableton, FL Studio, Reaper, Cubase), "
        "and the BeatBloom desktop app."),
      B("Open your DAW and rescan plug-ins. BeatBloom appears under <b>Hotwheelz Audio</b>."),
      P("Installed locations: /Library/Audio/Plug-Ins/Components/BeatBloom.component, /Library/Audio/Plug-Ins/VST3/BeatBloom.vst3, "
        "/Applications/BeatBloom.app. Builds are Universal (Apple Silicon and Intel), macOS 10.13 or newer.", small),
      P("Manual install (zip)", h2),
      P("Unzip <b>BeatBloom-1.0.0-macOS-bundles.zip</b>, copy the bundles to the folders above, then run this in Terminal to clear the "
        "download quarantine flag:"),
      P("<font face='Courier'>xattr -dr com.apple.quarantine ~/Downloads/BeatBloom.*  /Library/Audio/Plug-Ins/*/BeatBloom.*</font>", small)]

s += [Spacer(1, 14), P("The controls", h1)]
groups = [
 ("TONE", ORANGE, [("Low", "-12 to +12 dB", "Low shelf for kick and 808 weight. Push up for boom, pull down to clean up a muddy loop.",
                    "50 Hz (sub) · 80 Hz (kick body) · 120 Hz (low punch)"),
                   ("High", "-12 to +12 dB", "High shelf. Push up for crisp snares and hats, pull down for a darker, dustier beat.",
                    "Snap 4k (snare crack) · Air 8k (hat sparkle) · Sheen 12k (top sheen)")]),
 ("PUNCH", PINK, [("Compress", "0 to 10", "One-knob bus compressor. Higher values lower the threshold, raise the ratio and add auto make-up gain, "
                   "so the beat hits harder and sits together. The GR meter shows gain reduction.",
                   "Glue (smooth, ignores the sub) · Smash (fast, heavy) · Pump (slow release that breathes with the kick)"),
                  ("Transient", "-10 to +10", "Transient shaper. Up adds attack and knock to every hit. Down cuts sustain for a tighter, "
                   "drier beat. 0 does nothing.", "-")]),
 ("COLOR", LIME, [("Saturate", "0 to 10", "Adds harmonics and loudness so drums cut through on phone and laptop speakers.",
                   "Tape (warm, rounded) · Tube (rich, asymmetric) · Crunch (gritty, aggressive)")]),
 ("SPACE", CYAN, [("Width", "0 to 200%", "Stereo width. 100% is unchanged, 0% is mono. Above 100% the top end gets wider while the low end "
                   "below about 140 Hz is pulled to mono, so the kick and 808 stay centered.", "-"),
                  ("Room", "0 to 10", "Drum room send, high-passed at 300 Hz so the low end stays dry and tight.",
                   "Room (short, natural) · Plate (bright, smooth) · Hall (big and long)")]),
 ("OUTPUT", VIOLET, [("Input", "-18 to +18 dB", "Input gain. More input level means more compression and saturation.", "-"),
                     ("Mix", "0 to 100%", "Blend of the untouched beat (0%) and the full chain (100%). Lower it for parallel smash.", "-"),
                     ("Output", "-18 to +12 dB", "Final level. Use it to level-match against bypass so you judge the sound, not the volume.", "-"),
                     ("CLIP button", "On / Off", "Soft clipper after Output. Rounds peaks off just under -0.3 dBFS for extra loudness without "
                      "harsh digital overs. The CLIP meter shows how hard it's working.", "-")]),
]
for name, col, items in groups:
    data = [[P("<b>Fader</b>", cell), P("<b>Range</b>", cell), P("<b>What it does</b>", cell), P("<b>Mode menu</b>", cell)]]
    data[0] = ["Fader", "Range", "What it does", "Mode menu"]
    for f, r, d, m in items:
        data.append([P(f, cellb), P(r, cell), P(d, cell), P(m, cell)])
    s.append(KeepTogether([P(name, ParagraphStyle("g", parent=h2, textColor=col)), tbl(data, [0.9 * inch, 0.95 * inch, 2.85 * inch, 2.2 * inch], col)]))

s += [P("Meters", h2),
      B("<b>GR</b>: compressor gain reduction, 0 to -18 dB (grows downward)."),
      B("<b>CLIP</b>: how much the soft clipper is shaving off peaks (only when CLIP is on)."),
      B("<b>IN / OUT</b>: peak level in dBFS. Keep OUT out of the red at the top.")]

s += [PageBreak(), P("Working with BeatBloom", h1),
      P("Fader handling", h2),
      B("<b>Double-click</b> a fader to reset it to its default."),
      B("Hold <b>Cmd</b> while dragging for fine adjustments. You can also click a value box and type a number."),
      B("Low, High, Transient, Width, Input and Output fill from the center; the others fill from the bottom."),
      P("Resizing", h2),
      P("Drag the grip in the bottom-right corner. The window scales from 70% to 200% and keeps its shape. "
        "Everything is drawn as vectors, so it stays sharp on Retina screens. Your DAW session remembers the size."),
      P("Presets", h2),
      B("Choose from the preset menu, or step through presets with the <b>&lt;</b> and <b>&gt;</b> buttons."),
      B("<b>Save</b> stores your settings as a user preset. User presets appear under <b>USER</b> in the menu and are kept in "
        "~/Library/Audio/Presets/Hotwheelz Audio/BeatBloom/ as .bbpreset files you can back up or share."),
      B("Factory presets also show up in your DAW's own program/preset list."),
      P("A/B compare", h2),
      P("Click <b>A</b> or <b>B</b> to switch between two complete settings slots. Each slot remembers its own settings. "
        "<b>A&gt;B</b> copies the current slot into the other one so you can tweak from the same starting point."),
      P("Desktop app", h2),
      P("BeatBloom.app runs the same chain on live audio input without a DAW, for example a drum machine, MPC or sampler plugged "
        "into your interface. Open <b>Options &gt; Audio/MIDI Settings</b> to pick your input and output devices. The first launch "
        "asks for microphone (audio input) permission.")]

s += [P("Quick recipes", h2),
      tbl([["Goal", "Try this"],
           [P("Kick doesn't knock", cell), P("Transient +4 to +6, Low +2 on 80 Hz, Compress 5 on Smash.", cell)],
           [P("808 gets lost on phones", cell), P("Saturate 4 on Tube, Low +3 on 50 Hz, Clip on.", cell)],
           [P("Loop sounds flat and dull", cell), P("High +3 on Air, Width 120%, Compress 4 on Glue.", cell)],
           [P("Too boomy / roomy sample", cell), P("Transient -4, Low -2 on 120 Hz, Width 95%.", cell)],
           [P("Parallel smash", cell), P("Compress 9 on Smash, Saturate 3 on Crunch, then Mix 40-60%.", cell)],
           [P("Louder without overs", cell), P("Turn on Clip, then raise Input until the CLIP meter moves 1-3 dB.", cell)]],
          [2.0 * inch, 4.9 * inch], CYAN)]

s += [PageBreak(), P("Factory presets", h1),
      P("All 20 presets, with their settings. Fader values are 0–10 unless shown in dB.", small)]
data = [["#", "Preset", "Type", "Low", "High", "Comp", "Trans", "Sat", "Width", "Room", "Mix", "Clip"]]
for i, (n, cat, rest) in enumerate(rows, 1):
    v = [x.strip().rstrip("f") for x in rest.split(",")]
    f = lambda x: x if x.startswith("-") or x == "0.0" else "+" + x
    data.append([str(i), P(n.replace("&", "&amp;"), cellb), cat, f"{f(v[0])} {modes['low'][int(v[1])]}", f"{f(v[2])} {modes['high'][int(v[3])]}",
                 f"{v[4]} {modes['comp'][int(v[5])]}", f(v[6]), f"{v[7]} {modes['sat'][int(v[8])]}", v[9].rstrip('0').rstrip('.') + "%",
                 f"{v[10]} {modes['room'][int(v[11])]}", v[13].rstrip('0').rstrip('.') + "%", "On" if v[15] == "1" else "-"])
t = tbl(data, [0.24 * inch, 1.28 * inch, 0.6 * inch, 0.66 * inch, 0.74 * inch, 0.7 * inch, 0.42 * inch, 0.7 * inch, 0.46 * inch, 0.66 * inch, 0.38 * inch, 0.32 * inch], VIOLET)
t.setStyle(TableStyle([("FONTSIZE", (0, 0), (-1, -1), 7.4)]))
s += [t]

s += [P("Troubleshooting", h2),
      B("<b>Not showing up in Logic:</b> open Logic's Plug-in Manager and click Reset &amp; Rescan Selection. In Terminal, "
        "<font face='Courier'>auval -v aufx Btbm Hwlz</font> should end with AU VALIDATION SUCCEEDED."),
      B("<b>\"BeatBloom can't be opened\":</b> right-click &gt; Open, or use Privacy &amp; Security &gt; Open Anyway (unsigned build)."),
      B("<b>No sound in the desktop app:</b> check the input device in Audio/MIDI Settings and microphone permission in "
        "System Settings &gt; Privacy &amp; Security &gt; Microphone."),
      B("<b>Kick sounds smaller with Width up:</b> that shouldn't happen (lows stay mono), but check Room isn't masking it and that "
        "your own stereo tools after BeatBloom aren't widening the lows."),
      P("Specifications", h2),
      tbl([["Item", "Detail"], ["Formats", "AU, VST3, standalone app (macOS)"], ["Architecture", "Universal: arm64 + x86_64"],
           ["Channels", "Mono to Mono, Mono to Stereo, Stereo to Stereo"], ["Latency", "0 samples"],
           ["Sample rates", "44.1–192 kHz"], ["Plug-in IDs", "Manufacturer Hwlz, Plug-in Btbm"]], [1.6 * inch, 5.3 * inch], PINK),
      Spacer(1, 10),
      P("BeatBloom is an original design by Hotwheelz Audio. It isn't affiliated with or endorsed by any other plug-in maker. "
        "Built with JUCE. AU is a trademark of Apple Inc.; VST is a trademark of Steinberg Media Technologies GmbH.", small)]
doc.build(s)
print("wrote manual")
