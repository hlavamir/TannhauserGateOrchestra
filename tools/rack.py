#!/usr/bin/env python3
"""Prepares an Instrument Rack saved in Ableton Live for the download, or checks one.

  tools/rack.py clean <saved.adg> <out.adg>   puts the 16 most important controls on the macros, then checks
  tools/rack.py check <rack.adg>              fails if the rack holds a folder path or a mapping is missing

Live writes folder paths into some files, and the plugin's own state inside can carry the path of a recording. Neither may be published.
"""
import gzip, re, struct, sys

MACROS = ["Alien", "Motion", "Attack", "Distance", "Room length", "Space guard", "Dry/Wet", "Volume"] + [f"{p} Level" for p in range(1, 9)]
# The ids of all parameters the host sees, in its order, see hosted() in src/params.h: main knobs, then level, up/down, width, solo and on of the eight players
ORDER = list(range(1, 9)) + [p * 100 + q for q in (2, 34, 21, 1, 0) for p in range(1, 9)]
SETTINGS = re.compile(r"<PluginParameterSettings .*?</PluginParameterSettings>", re.S)


def state(xml):
    return [bytes.fromhex("".join(s.split())) for s in re.findall(r"<ProcessorState>([0-9A-Fa-f\s]*)</", xml)]


def arrange(xml):
    """Live keeps its own list of the parameters in the rack, so the order has to be right there too."""
    raw = state(xml)[0]
    values = dict(struct.unpack_from("<id", raw, 12 + i * 12) for i in range(struct.unpack_from("<i", raw, 8)[0]))
    at = iter(range(len(ORDER)))

    def one(m):
        i = next(at)
        s = re.sub(r'(<ParameterId Value=")[^"]*', rf"\g<1>{ORDER[i]}", m[0])
        s = re.sub(r'(<MacroControlIndex Value=")[^"]*', rf"\g<1>{i if i < len(MACROS) else -1}", s)
        if 8 <= i < len(MACROS):      # a level goes from 0 to 1
            pad = "\n" + "\t" * 8
            s = s.replace("<MidiControllerRange />", f'<MidiControllerRange>{pad}\t<MidiControllerRange Id="0">{pad}\t\t<Min Value="0" />{pad}\t\t<Max Value="1" />{pad}\t</MidiControllerRange>{pad}</MidiControllerRange>')
        return s

    if len(SETTINGS.findall(xml)) != len(ORDER):
        sys.exit("FAIL  the rack was saved with another list of parameters")
    xml = SETTINGS.sub(one, xml)
    for i, name in enumerate(MACROS):
        xml = re.sub(rf'(<MacroDisplayNames\.{i} Value=")[^"]*"', lambda m: m[1] + name + '"', xml)
        if i >= 8:      # macros go from 0 to 127
            xml = re.sub(rf'(<MacroControls\.{i}>\s*<LomId [^>]*>\s*<Manual Value=")[^"]*', lambda m: m[1] + f"{values[ORDER[i]] * 127:.6g}", xml)
    return re.sub(r'(<NumVisibleMacroControls Value=")\d+', rf"\g<1>{len(MACROS)}", xml)


def check(xml):
    bad = []
    states = state(xml)
    if len(states) != 1 or states[0][:4] != b"FOR1":
        bad.append("the plugin's state is missing")
    for what, text in [("the rack", xml)] + [("the plugin's state", s.decode("latin-1")) for s in states]:
        for m in re.findall(r"(?:/Users/|/Volumes/|/home/|[A-Z]:\\)[^\"<\0]*", text):
            bad.append(f"{what} holds a folder path")
    for tag, value in re.findall(r'<(RelativePath|Path|Annotation|MacroAnnotations\.\d+) Value="([^"]+)"', xml):
        bad.append(f"{tag} is not empty")
    number = lambda p, k: int(re.search(k + r' Value="(-?\d+)"', p)[1])
    listed = SETTINGS.findall(xml)
    if [number(p, "ParameterId") for p in listed] != ORDER:
        bad.append("the parameters are not in the order of the plugin")
    if [number(p, "MacroControlIndex") for p in listed] != list(range(len(MACROS))) + [-1] * (len(ORDER) - len(MACROS)):
        bad.append("the macros do not move the main knobs and player levels in order")
    if f'<NumVisibleMacroControls Value="{len(MACROS)}"' not in xml:
        bad.append("not all macros are visible")
    for i, name in enumerate(MACROS):
        if f'<MacroDisplayNames.{i} Value="{name}"' not in xml:
            bad.append(f"macro {i + 1} is not called {name}")
    return bad


def main():
    if len(sys.argv) not in (3, 4) or sys.argv[1] not in ("clean", "check"):
        sys.exit(__doc__)
    xml = gzip.open(sys.argv[2], "rt", encoding="utf-8").read()
    if sys.argv[1] == "clean":
        xml = arrange(xml)
    bad = check(xml)
    if bad:
        sys.exit("\n".join("FAIL  " + b for b in bad))
    if sys.argv[1] == "clean":
        with open(sys.argv[3], "wb") as f, gzip.GzipFile("", "wb", fileobj=f, mtime=0) as z:
            z.write(xml.encode("utf-8"))
    print("ok    the rack moves the main knobs and player levels, and holds no folder paths")


main()
