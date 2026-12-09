#!/usr/bin/env python3
# Magma Delay - Copyright (C) 2026 LexLongcoding
# SPDX-License-Identifier: AGPL-3.0-or-later
"""
Builds docs/MagmaDelay-User-Manual.pdf.

The version comes from CMakeLists.txt, and the parameter ranges and defaults are read from
Source/PluginProcessor.cpp, so re-run this after changing parameters.
Requires: pip install reportlab pillow       Run from anywhere: python3 docs/manual/make_manual.py
"""
import os, re
from reportlab.lib.pagesizes import letter
from reportlab.lib.units import inch
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.utils import ImageReader
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Table, TableStyle,
                                Image, PageBreak, KeepTogether, NextPageTemplate, CondPageBreak)

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "docs", "MagmaDelay-User-Manual.pdf")
IMG = os.path.join(ROOT, "docs", "images")
VERSION = re.search(r"project\(MagmaDelay VERSION ([0-9.]+)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)
PROC = open(os.path.join(ROOT, "Source", "PluginProcessor.cpp")).read()

# ---------------------------------------------------------------- palette (from MagmaLookAndFeel.h)
INK_DARK = colors.HexColor("#0A0414")
VIOLET   = colors.HexColor("#A14BFF")
PINK     = colors.HexColor("#FF2BD6")
MAGMA    = colors.HexColor("#FF5A1F")
CYAN     = colors.HexColor("#19F0FF")
ACID     = colors.HexColor("#C6FF1A")
AMBER    = colors.HexColor("#FFC21A")
INK      = colors.HexColor("#14101E")
SOFT     = colors.HexColor("#F6F2FB")
RULE     = colors.HexColor("#DED6EA")
MUTED    = colors.HexColor("#6A6080")
HEAD     = colors.HexColor("#2A0F45")

S = {
    "h1":   ParagraphStyle("h1", fontName="Helvetica-Bold", fontSize=21, leading=25, textColor=INK, spaceBefore=2, spaceAfter=10),
    "h2":   ParagraphStyle("h2", fontName="Helvetica-Bold", fontSize=13, leading=17, textColor=colors.HexColor("#C2268F"), spaceBefore=12, spaceAfter=5),
    "h3":   ParagraphStyle("h3", fontName="Helvetica-Bold", fontSize=10.5, leading=14, textColor=INK, spaceBefore=8, spaceAfter=3),
    "body": ParagraphStyle("body", fontName="Helvetica", fontSize=9.8, leading=13.8, textColor=INK, spaceAfter=6),
    "bul":  ParagraphStyle("bul", fontName="Helvetica", fontSize=9.8, leading=13.6, textColor=INK, leftIndent=14, bulletIndent=3, spaceAfter=2.5),
    "cell": ParagraphStyle("cell", fontName="Helvetica", fontSize=8.8, leading=11.2, textColor=INK),
    "head": ParagraphStyle("head", fontName="Helvetica-Bold", fontSize=8.6, leading=10.8, textColor=colors.white),
    "cap":  ParagraphStyle("cap", fontName="Helvetica-Oblique", fontSize=8.4, leading=11, textColor=MUTED, alignment=TA_CENTER, spaceBefore=3, spaceAfter=10),
    "note": ParagraphStyle("note", fontName="Helvetica", fontSize=9.2, leading=12.8, textColor=INK),
    "toc":  ParagraphStyle("toc", fontName="Helvetica", fontSize=10.5, leading=18, textColor=INK),
}

def P(t, s="body"): return Paragraph(t, S[s])
def bullets(items): return [Paragraph(i, S["bul"], bulletText="\u2022") for i in items]

def note(text, colour=PINK):
    t = Table([[Paragraph(text, S["note"])]], colWidths=[6.5 * inch])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), SOFT), ("LINEBEFORE", (0, 0), (0, -1), 3, colour),
                           ("LEFTPADDING", (0, 0), (-1, -1), 10), ("RIGHTPADDING", (0, 0), (-1, -1), 10),
                           ("TOPPADDING", (0, 0), (-1, -1), 7), ("BOTTOMPADDING", (0, 0), (-1, -1), 7)]))
    return t

def table(rows, widths, accent=HEAD):
    data = [[c if not isinstance(c, str) else Paragraph(c, S["head" if r == 0 else "cell"]) for c in row]
            for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1)
    st = [("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.4, RULE),
          ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 4),
          ("LEFTPADDING", (0, 0), (-1, -1), 5), ("RIGHTPADDING", (0, 0), (-1, -1), 5),
          ("BACKGROUND", (0, 0), (-1, 0), accent)]
    st += [("BACKGROUND", (0, r), (-1, r), SOFT) for r in range(2, len(rows), 2)]
    t.setStyle(TableStyle(st))
    return t

def shot(name, width=6.5 * inch, caption=None):
    path = os.path.join(IMG, name)
    iw, ih = ImageReader(path).getSize()
    out = [Image(path, width=width, height=width * ih / iw)]
    if caption: out.append(P(caption, "cap"))
    return KeepTogether(out)

def side_by_side(img, width, flow, gap=0.25 * inch):
    path = os.path.join(IMG, img)
    iw, ih = ImageReader(path).getSize()
    t = Table([[Image(path, width=width, height=width * ih / iw), flow]],
              colWidths=[width + gap, 6.5 * inch - width - gap])
    t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (-1, -1), 0),
                           ("RIGHTPADDING", (0, 0), (-1, -1), 0)]))
    return t

# ---------------------------------------------------------------- parameters from source
def default_of(pid):
    m = re.search(r"ParamIDs::" + pid + r", 1 \}, \"[^\"]*\",\s*(?:NormalisableRange<float> \([^)]*\)|\w+),\s*(-?[0-9.]+)f", PROC, re.S)
    return float(m.group(1)) if m else None

def bool_default(pid):
    m = re.search(r"ParamIDs::" + pid + r", 1 \}, \"[^\"]*\", (true|false)", PROC)
    return "On" if m and m.group(1) == "true" else "Off"

def choice_default(pid, table_name):
    m = re.search(r"ParamIDs::" + pid + r", 1 \},[^;]*?\),\s*(\d+)", PROC, re.S)
    idx = int(m.group(1)) if m else 0
    if table_name == "shape":
        names = ["Sine", "Triangle", "Ramp", "Square", "S & H", "Drift"]
    else:
        src = open(os.path.join(ROOT, "Source", "Parameters.h")).read()
        block = re.search(r"inline const Division " + table_name + r"\[\] = \{(.*?)\};", src, re.S).group(1)
        names = re.findall(r'\{ "([^"]+)"', block)
    return names[idx], names

def pct(v): return f"{round(v * 100)} %"

D_TIME = default_of("time"); D_FB = default_of("feedback"); D_MIX = default_of("mix"); D_TAPE = default_of("tape")
D_OUT = default_of("output"); D_RATE = default_of("lfoRate")
TDIV, TDIVS = choice_default("timeDiv", "delay")
LDIV, LDIVS = choice_default("lfoDiv", "lfo")
SHAPE, SHAPES = choice_default("lfoShape", "shape")

# engine constants
ENG = open(os.path.join(ROOT, "Source", "dsp", "TapeDelayEngine.h")).read()
TREF_HI, TREF_LO = map(float, re.search(r"return ([0-9.]+)f \+ \(([0-9.]+)f - ", ENG).groups())
LOFI_RATE = float(re.search(r"return hifi \+ \(([0-9.]+)f - hifi\)", ENG).group(1))

# ---------------------------------------------------------------- page decoration
def on_cover(c, doc):
    w, h = letter
    c.saveState()
    c.setFillColor(INK_DARK); c.rect(0, 0, w, h, fill=1, stroke=0)
    path = os.path.join(IMG, "full_hot.png")
    iw, ih = ImageReader(path).getSize()
    dw = w - 1.0 * inch; dh = dw * ih / iw
    c.drawImage(path, 0.5 * inch, h - 1.0 * inch - dh - 1.55 * inch, dw, dh)
    c.setFillColor(AMBER); c.setFont("Helvetica-Bold", 40)
    c.drawCentredString(w / 2, h - 1.45 * inch, "MAGMA DELAY")
    c.setFillColor(colors.HexColor("#EFE6FF")); c.setFont("Helvetica", 14)
    c.drawCentredString(w / 2, h - 1.85 * inch, "Variable-speed tape delay with an audio-reactive lava lamp")
    c.setFillColor(PINK); c.setFont("Helvetica-Bold", 12)
    c.drawCentredString(w / 2, 2.35 * inch, f"USER MANUAL  \u2022  VERSION {VERSION}")
    c.setFillColor(colors.HexColor("#B9A9D8")); c.setFont("Helvetica", 9.5)
    c.drawCentredString(w / 2, 1.95 * inch, "VST3 \u2022 AU \u2022 Standalone  |  Windows \u2022 macOS \u2022 Linux")
    c.drawCentredString(w / 2, 1.0 * inch, "Free and open source (AGPL-3.0-or-later)  \u2022  github.com/LexLongcoding/MagmaDelay")
    c.restoreState()

def on_page(c, doc):
    w, h = letter
    c.saveState()
    c.setFillColor(INK_DARK); c.rect(0, h - 0.42 * inch, w, 0.42 * inch, fill=1, stroke=0)
    c.setFillColor(AMBER); c.setFont("Helvetica-Bold", 9)
    c.drawString(0.75 * inch, h - 0.27 * inch, "MAGMA DELAY")
    c.setFillColor(colors.HexColor("#B9A9D8")); c.setFont("Helvetica", 8.5)
    c.drawRightString(w - 0.75 * inch, h - 0.27 * inch, f"User Manual \u2022 v{VERSION}")
    c.setStrokeColor(PINK); c.setLineWidth(1.2); c.line(0, h - 0.42 * inch, w, h - 0.42 * inch)
    c.setFillColor(MUTED); c.setFont("Helvetica", 8.5)
    c.drawCentredString(w / 2, 0.45 * inch, str(doc.page))
    c.restoreState()

# ---------------------------------------------------------------- content
story = [NextPageTemplate("body"), PageBreak()]

story += [P("Contents", "h1")]
toc = ["1. Quick start", "2. The screen", "3. Tape Echo panel", "4. Modulation panel",
       "5. How the tape works", "6. Lo-Fi mode", "7. The lava lamp", "8. Recipes",
       "9. Installing", "10. Specifications, CPU and credits"]
story += [P(t, "toc") for t in toc]
story += [Spacer(1, 14), note(
    "Magma Delay's echo is modelled on the orange <b>analog</b> flavour of the Delay mode in the "
    "<b>Warps Parasite</b> firmware for the Mutable Instruments Warps Eurorack module: a tape loop whose speed sets the "
    "delay time, with filtering, hiss and saturation in the feedback path. It adds tempo sync, an assignable LFO, a tape "
    "drive control, wow &amp; flutter and a Lo-Fi switch.", VIOLET), PageBreak()]

# 1 quick start
story += [P("1. Quick start", "h1")]
story += bullets([
    "Put Magma Delay on an insert (mono or stereo) or on a send/return bus. On a send, turn <b>MIX</b> fully up so only the echoes come back.",
    "Set <b>TIME</b> by ear, or press <b>SYNC</b> under it and pick a note value such as 1/8 D (dotted eighth).",
    "Raise <b>FEEDBACK</b> for more repeats. Each repeat gets darker and a little more saturated, like tape. Above about 92 % the echoes keep building on their own into a controlled, saturated self-oscillation.",
    "Turn up <b>TAPE</b> to push the signal harder into the tape: thicker, more compressed, more harmonics.",
    "For movement, raise <b>&gt; TIME</b> in the Modulation panel a little (5-15 %) for tape warble, or <b>&gt; FEEDBACK</b> for repeats that swell and fade.",
    "Flip <b>LO-FI</b> for a cheaper, wobblier, grittier tape machine.",
])
story += [Spacer(1, 6), note("Double-click any knob to return it to its default. Click a value under a knob to type an exact number. "
                             "The window can be resized from the bottom-right corner; it keeps its proportions.", CYAN)]

# 2 screen
story += [PageBreak(), P("2. The screen", "h1"), shot("full_idle.png", caption="Magma Delay at rest: Tape Echo panel (left), lava lamp (centre), Modulation panel (right).")]
story += bullets([
    "<b>Tape Echo</b> (left): the delay itself: time, feedback, mix, tape saturation, Lo-Fi and output level.",
    "<b>Lava lamp</b> (centre): shows the input and output of the effect. It is decoration only; it doesn't change the sound.",
    "<b>Modulation</b> (right): one LFO with a rate or synced note value, a shape, a small scope, and an amount for each of the four targets.",
    "When the LFO is modulating a knob, a thin white ring runs from the knob's setting to its live value, with a dot at the live value.",
])

# 3 tape panel
story += [PageBreak(), P("3. Tape Echo panel", "h1")]
tape_rows = [
    ["Control", "Range (default)", "What it does"],
    ["TIME", f"5 ms - 4 s ({D_TIME:g} ms)", f"Delay time. Up to {TREF_HI:g} s the tape runs at full speed; longer times slow the tape, so long echoes get darker and grittier (see section 5). Turning the knob glides the tape heads, so the echoes bend in pitch like a real tape machine. Greyed out while SYNC is on."],
    ["SYNC", f"Off / On ({bool_default('timeSync')})", "Locks the delay time to the host tempo. The menu next to it picks the note value."],
    ["Division menu", f"{TDIVS[0]} - {TDIVS[-1]} ({TDIV})", "Note value for synced time. D = dotted, T = triplet. Times longer than 4 s are capped at 4 s. In the Standalone app the tempo is 120 BPM."],
    ["FEEDBACK", f"0 - 100 % ({pct(D_FB)})", "How much of the echo is recorded back onto the tape. Each pass goes through a low cut (about 77 Hz), a high cut that opens up as feedback rises, a touch of hiss and the tape saturation. Self-oscillation starts above about 92 %."],
    ["MIX", f"0 - 100 % ({pct(D_MIX)})", "Dry/wet balance with an equal-power curve. 100 % = echoes only (use this on a send)."],
    ["TAPE", f"0 - 100 % ({pct(D_TAPE)})", "Tape saturation: drives the signal 0 to +24 dB into the tape. The echo level is partly made up automatically, so high settings sound denser and more compressed rather than just louder. At 0 % it matches the gentle saturation of the Warps original."],
    ["LO-FI", f"Off / On ({bool_default('lofi')})", "Switches to a cheap, worn tape machine (section 6). Switching audibly slows the tape down or speeds it up for about a third of a second."],
    ["OUTPUT", f"-24 to +12 dB ({D_OUT:+g} dB)", "Overall output level after the mix."],
]
story += [side_by_side("panel_tape.png", 2.05 * inch, table(tape_rows, [0.8 * inch, 1.05 * inch, 2.4 * inch]))]

# 4 modulation panel
story += [PageBreak(), P("4. Modulation panel", "h1")]
mod_rows = [
    ["Control", "Range (default)", "What it does"],
    ["RATE", f"0.02 - 20 Hz ({D_RATE:g} Hz)", "LFO speed when SYNC is off. Greyed out while SYNC is on."],
    ["SYNC", f"Off / On ({bool_default('lfoSync')})", "Locks the LFO to the host tempo. While the host plays, the LFO follows the song position, so its cycle starts on the bar and stays locked when you jump around."],
    ["Division menu", f"{LDIVS[0]} - {LDIVS[-1]} ({LDIV})", "Length of one LFO cycle when synced."],
    ["SHAPE", f"{', '.join(SHAPES)} ({SHAPE})", "Ramp rises then jumps back. S &amp; H picks a new random level each cycle. Drift glides smoothly between random levels, good for natural tape wander."],
    ["Scope", "-", "Shows the shape and a dot riding it at the LFO's live position."],
    ["&gt; TIME", "-100 to +100 % (0 %)", "Modulates the delay time by up to one octave up or down at full depth: vibrato, warble and dive-bomb pitch effects. Has no ring while time is synced, but still works."],
    ["&gt; FEEDBACK", "-100 to +100 % (0 %)", "Adds to or subtracts from FEEDBACK (100 % = the full knob range). Good for repeats that bloom and die away."],
    ["&gt; MIX", "-100 to +100 % (0 %)", "Moves the dry/wet balance: echoes that pulse in and out."],
    ["&gt; TAPE", "-100 to +100 % (0 %)", "Moves the tape drive: the echoes breathe between clean and crunchy."],
]
story += [side_by_side("panel_mod.png", 2.05 * inch, table(mod_rows, [0.8 * inch, 1.05 * inch, 2.4 * inch], accent=colors.HexColor("#3B5410")))]
story += [Spacer(1, 8), note("Negative amounts invert the LFO for that target. For example, > FEEDBACK at +40 % with > MIX at -40 % makes the echoes "
                             "get longer exactly when they get quieter.", ACID)]

# 5 tape model
story += [PageBreak(), P("5. How the tape works", "h1")]
story += [P("Inside Magma Delay is a loop of virtual tape with a record head and a playback head. Like the Warps Parasite delay, "
            "it doesn't make long delays by storing more audio; it slows the tape down. Slower tape records fewer samples per "
            "second, so long echoes lose top end and pick up a grainy, aliased edge. That is the sound of the module, and it is on purpose.")]
rows = [["Delay time", "Tape speed (clean)", "Recorded bandwidth (clean)", "Tape speed (Lo-Fi)", "Recorded bandwidth (Lo-Fi)"]]
for t in [0.1, 0.45, 1.2, 2.0, 3.0, 4.0]:
    hi = 48000 * min(1.0, TREF_HI / t); lo = LOFI_RATE * min(1.0, TREF_LO / t)
    rows.append([f"{t:g} s" if t >= 1 else f"{int(t*1000)} ms", f"{hi/1000:.1f} k cells/s", f"~{0.45*hi/1000:.1f} kHz",
                 f"{lo/1000:.1f} k cells/s", f"~{min(0.5*lo, 4200)/1000:.1f} kHz"])
story += [table(rows, [1.0 * inch, 1.3 * inch, 1.45 * inch, 1.3 * inch, 1.45 * inch])]
story += [P("Bandwidth figures are approximate. Clean mode filters the signal before recording it (anti-aliasing); Lo-Fi mode doesn't, "
            "and its playback head is also limited to about 4.2 kHz.", "cap")]
story += [P("The feedback path", "h2")]
story += bullets([
    "<b>Hiss</b>: a little noise is added on every pass, as on the Warps original. It's quiet in clean mode and stronger in Lo-Fi.",
    "<b>Low cut</b> at about 77 Hz stops low end from piling up into mud.",
    "<b>High cut</b> that follows the FEEDBACK knob: low feedback gives dark, fading repeats; high feedback keeps them brighter (up to about 8 kHz).",
    "<b>Gain curve</b>: the Warps curve, rescaled so the loop only runs away above about 92 % of the knob (on the module it starts at about 70 %).",
    "<b>Saturation</b>: a slightly asymmetric soft clipper (it adds even harmonics like tape). TAPE sets how hard it is driven. Because it sits inside the loop, "
    "self-oscillation never explodes; it settles into a warm, compressed drone.",
])
story += [P("Pitch effects", "h2"), P("Changing the delay time doesn't jump; the heads glide over about 0.2 s, so sweeping TIME (or modulating it) "
            "repitches the echoes already on the tape. A gentle wow (0.5 Hz) and flutter (6 Hz) are always present at a very low level in clean mode, "
            "for life rather than effect.")]

# 6 lofi
lofi = [P("6. Lo-Fi mode", "h1")] + bullets([
    f"Tape rate drops to {LOFI_RATE/1000:g} kHz, and delays longer than {TREF_LO:g} s slow the tape further.",
    "Sample-and-hold heads and no anti-alias filter: crunchy aliasing like early digital delays and cheap samplers.",
    "9-bit tape: quantisation grit on the echoes.",
    "Narrower band on the echoes: roughly 220 Hz - 4.2 kHz, like a telephone or a worn cassette.",
    "About five times more hiss, and about eight times more wow &amp; flutter.",
    "The dry signal is never affected; only the echoes are degraded.",
])
lofi += [note("Toggling LO-FI while echoes are playing makes the tape audibly slow down (or speed up) for about a third of a second. "
               "Automate the switch for tape-stop style transitions.", AMBER)]
story += [PageBreak()] + lofi

# 7 lamp
story += [Spacer(1, 10), P("7. The lava lamp", "h1")]
lamp = Table([[Image(os.path.join(IMG, "lamp_idle.png"), width=1.55 * inch, height=1.55 * inch * 550 / 300),
               Image(os.path.join(IMG, "lamp_hot.png"), width=1.55 * inch, height=1.55 * inch * 550 / 300)],
              [P("No audio: the wax drifts slowly in UV violet.", "cap"), P("Loud input and echoes: hot orange/yellow wax and bubbles.", "cap")]],
             colWidths=[3.25 * inch, 3.25 * inch])
lamp.setStyle(TableStyle([("ALIGN", (0, 0), (-1, -1), "CENTER")]))
story += [lamp]
story += bullets([
    "<b>Input level heats the wax.</b> More input makes the blobs heat up, rise and move faster, and shifts their colour from magenta toward red and orange.",
    "<b>Echo (wet) level</b> swells the blobs, pushes the hottest wax toward yellow and brightens the glow on the poster behind the lamp.",
    "<b>Transients</b> (drum hits, plucks) release bubbles from the bottom of the lamp.",
    "The black-light floral poster behind the lamp is drawn by the plugin itself (no image files), so it stays sharp at any window size.",
])
story += [note("The lamp is drawn about 30 times a second and costs roughly 2-3 ms per frame on one CPU core while the window is open, and nothing when "
               "it's closed. It runs separately from the audio, so it can't cause clicks or dropouts.", CYAN)]

# 8 recipes
story += [PageBreak(), P("8. Recipes", "h1")]
rec = [["Sound", "Settings"],
       ["Rockabilly slapback", "TIME 90-130 ms, FEEDBACK 0-10 %, MIX 30 %, TAPE 40 %."],
       ["Dub echo", "SYNC on, 1/4 D, FEEDBACK 75-88 %, MIX 40 %, TAPE 55 %. Ride FEEDBACK past 92 % for build-ups, then pull it back."],
       ["Tape chorus / warble", "TIME 15-25 ms, FEEDBACK 0 %, MIX 50 %, &gt; TIME +20 %, RATE 0.8 Hz, Sine."],
       ["Seasick vintage", "LO-FI on, TIME 350 ms, FEEDBACK 55 %, &gt; TIME +10 %, Drift, RATE 0.3 Hz."],
       ["Pumping echoes", "SYNC on (both), LFO 1/4, Ramp, &gt; MIX -60 %, MIX 50 %: echoes duck on the beat and swell back."],
       ["Breathing saturation", "LFO 2 bars, Triangle, &gt; TAPE +70 %, TAPE 30 %, FEEDBACK 60 %."],
       ["Ambient wash", "TIME 2.5-4 s, FEEDBACK 80 %, MIX 45 %, TAPE 20 %, &gt; TIME +4 %, Drift 0.1 Hz. Long times make the tape slow and dark."],
       ["Self-oscillating drone", "FEEDBACK 100 %, TAPE 70 %, then sweep TIME by hand: the drone repitches like a tape loop."]]
story += [table(rec, [1.6 * inch, 4.9 * inch])]

# 9 install
story += [Spacer(1, 12), P("9. Installing", "h1")]
story += [P("Download the zip for your system from the Releases page: <b>github.com/LexLongcoding/MagmaDelay/releases</b>. "
            "Each download contains the plugin(s), the Standalone app, install notes and this manual.")]
inst = [["System", "Plugin", "Copy to"],
        ["Windows", "Magma Delay.vst3 (whole folder)", "C:\\Program Files\\Common Files\\VST3\\"],
        ["macOS", "Magma Delay.vst3", "~/Library/Audio/Plug-Ins/VST3/"],
        ["macOS", "Magma Delay.component (Audio Unit)", "~/Library/Audio/Plug-Ins/Components/"],
        ["Linux", "Magma Delay.vst3 (whole folder)", "~/.vst3/"]]
story += [table(inst, [1.0 * inch, 2.4 * inch, 3.1 * inch])]
story += [Spacer(1, 6)] + bullets([
    "<b>Windows</b>: if SmartScreen shows \"Windows protected your PC\" for the Standalone app, click <i>More info</i> \u2192 <i>Run anyway</i> (the app isn't signed with a paid certificate).",
    "<b>macOS</b>: the downloads aren't notarized. If macOS says a file is damaged or can't be opened, run "
    "<font face='Courier'>xattr -dr com.apple.quarantine</font> on the copied file (full commands are in INSTALL-macOS.txt), then rescan.",
    "<b>Linux</b>: make the Standalone executable if needed (<font face='Courier'>chmod +x</font>). ALSA and JACK are supported.",
    "Rescan plugins in your DAW. Magma Delay is listed under effects / delay, by <i>Magma Audio</i>.",
])

# 10 specs
story += [PageBreak(), P("10. Specifications, CPU and credits", "h1")]
spec = [["", ""],
        ["Formats", "VST3 (Windows, macOS, Linux), AU (macOS), Standalone"],
        ["Channels", "Mono in / mono out, mono in / stereo out, stereo in / stereo out"],
        ["Sample rates", "Any (tested at 44.1, 48 and 96 kHz). The tape runs at up to 48 kHz internally, so the character is the same at any host rate."],
        ["Latency", "None (0 samples)"],
        ["Audio CPU", "About 0.5 % of one core (stereo, 48 kHz, all controls at maximum)"],
        ["UI CPU", "About 2-3 ms per frame at 30 fps while the window is open"],
        ["Tail", "Reports a 10 s tail, so hosts keep echoes ringing after playback stops"]]
t = table(spec, [1.3 * inch, 5.2 * inch]); story += [t]
story += [P("Credits", "h2")]
story += bullets([
    "Delay design based on the Delay mode of the <b>Warps Parasite</b> firmware by Matthias Puech, which extends <b>Mutable Instruments Warps</b> "
    "by Emilie Gillet (both MIT licensed). Magma Delay is a re-implementation, not a copy of the firmware code. See THIRD_PARTY_NOTICES.md.",
    "Built with <b>JUCE</b> (juce.com).",
    "Magma Delay is free, open-source software: GNU AGPL v3.0 or later. Source code: github.com/LexLongcoding/MagmaDelay",
])

# ---------------------------------------------------------------- build
import sys
if "--check" in sys.argv:
    print(D_TIME, D_FB, D_MIX, D_TAPE, D_OUT, D_RATE, TDIV, LDIV, SHAPE, TREF_HI, TREF_LO, LOFI_RATE, bool_default("lofi")); sys.exit()
doc = BaseDocTemplate(OUT, pagesize=letter, leftMargin=inch, rightMargin=inch, topMargin=0.85 * inch, bottomMargin=0.8 * inch,
                      title="Magma Delay User Manual", author="LexLongcoding", subject=f"Magma Delay {VERSION}")
frame = Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")
doc.addPageTemplates([PageTemplate(id="cover", frames=[frame], onPage=on_cover),
                      PageTemplate(id="body", frames=[frame], onPage=on_page)])
doc.build(story)
print("wrote", OUT)
