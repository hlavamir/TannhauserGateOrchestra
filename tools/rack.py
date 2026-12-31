#!/usr/bin/env python3
"""Prepares an Instrument Rack saved in Ableton Live for the download, or checks one.

  tools/rack.py clean <saved.adg> <out.adg>   names the macros after what they move, then checks
  tools/rack.py check <rack.adg>              fails if the rack holds a folder path or a mapping is missing

Live writes folder paths into some files, and the plugin's own state inside can carry the path of a recording. Neither may be published.
"""
import gzip, re, sys

MACROS = ["Alien", "Motion", "Swell", "Distance", "Room length", "Space guard", "Dry/Wet", "Volume"]


def check(xml):
    bad = []
    states = [bytes.fromhex("".join(s.split())) for s in re.findall(r"<ProcessorState>([0-9A-Fa-f\s]*)</", xml)]
    if len(states) != 1 or states[0][:4] != b"FOR1":
        bad.append("the plugin's state is missing")
    for what, text in [("the rack", xml)] + [("the plugin's state", s.decode("latin-1")) for s in states]:
        for m in re.findall(r"(?:/Users/|/Volumes/|/home/|[A-Z]:\\)[^\"<\0]*", text):
            bad.append(f"{what} holds a folder path")
    for tag, value in re.findall(r'<(RelativePath|Path|Annotation|MacroAnnotations\.\d+) Value="([^"]+)"', xml):
        bad.append(f"{tag} is not empty")
    macro = {}
    for p in re.findall(r"<PluginParameterSettings .*?</PluginParameterSettings>", xml, re.S):
        g = lambda k: int(re.search(k + r' Value="(-?\d+)"', p)[1])
        if g("MacroControlIndex") >= 0:
            macro[g("MacroControlIndex")] = g("ParameterId")
    if macro != {i: i + 1 for i in range(8)}:
        bad.append(f"the macros do not move the eight main knobs in order: {macro}")
    for i, name in enumerate(MACROS):
        if f'<MacroDisplayNames.{i} Value="{name}"' not in xml:
            bad.append(f"macro {i + 1} is not called {name}")
    return bad


def main():
    if len(sys.argv) not in (3, 4) or sys.argv[1] not in ("clean", "check"):
        sys.exit(__doc__)
    xml = gzip.open(sys.argv[2], "rt", encoding="utf-8").read()
    if sys.argv[1] == "clean":
        for i, name in enumerate(MACROS):
            xml = re.sub(rf'(<MacroDisplayNames\.{i} Value=")[^"]*"', lambda m: m[1] + name + '"', xml)
    bad = check(xml)
    if bad:
        sys.exit("\n".join("FAIL  " + b for b in bad))
    if sys.argv[1] == "clean":
        with open(sys.argv[3], "wb") as f, gzip.GzipFile("", "wb", fileobj=f, mtime=0) as z:
            z.write(xml.encode("utf-8"))
    print("ok    the rack moves the eight main knobs and holds no folder paths")


main()
