"""Collect the license texts that a binary release must carry.

    python3 tools/make-notices.py <JUCE source folder>

Run it again after changing the JUCE version or the third-party code. It writes licenses/THIRD_PARTY_LICENSES.txt.
"""
import json
import pathlib
import sys

root = pathlib.Path(__file__).resolve().parent.parent
juce = pathlib.Path(sys.argv[1])
modules = juce / "modules"
versions = {p["name"]: p.get("versionInfo", "") for p in json.loads((juce / "JUCE.spdx.json").read_text("utf-8"))["packages"]}


def jpeg():
    text = (modules / "juce_graphics/image_formats/jpglib/README").read_text("latin-1")
    start = text.index("LEGAL ISSUES\n====")
    return "This software is based in part on the work of the Independent JPEG Group.\n\n" + text[start:text.index("REFERENCES\n====")]


graphics, codecs, vst3 = "juce_graphics", "juce_audio_formats/codecs", "juce_audio_processors_headless/format_types/VST3_SDK"
parts = [
    ("CMU Pronouncing Dictionary", "", root / "third_party/cmudict/LICENSE"),
    ("Flite letter-to-sound model", "", root / "third_party/flite_lts/COPYING"),
    ("JUCE", versions["JUCE"], "Copyright (c) Raw Material Software Limited. https://juce.com\n"
     "Used under the GNU Affero General Public License, version 3. The text is in LICENSE.txt.\n"),
    ("VST3 SDK", versions["VST3 SDK"], modules / vst3 / "LICENSE.txt"),
    ("VST3 SDK: base", versions["VST3 SDK"], modules / vst3 / "base/LICENSE.txt"),
    ("VST3 SDK: public.sdk", versions["VST3 SDK"], modules / vst3 / "public.sdk/LICENSE.txt"),
    ("VST3 SDK: pluginterfaces", versions["VST3 SDK"], modules / vst3 / "pluginterfaces/LICENSE.txt"),
    ("zlib", versions["zlib"], modules / "juce_core/zip/zlib/LICENSE"),
    ("HarfBuzz", versions["HarfBuzz"], modules / graphics / "fonts/harfbuzz/COPYING"),
    ("SheenBidi", versions["SheenBidi"], modules / graphics / "unicode/sheenbidi/LICENSE"),
    ("LunaSVG", versions["LunaSVG"], modules / graphics / "drawables/lunasvg/LICENSE"),
    ("PlutoVG", versions["PlutoVG"], modules / graphics / "drawables/lunasvg/plutovg/LICENSE"),
    ("libpng", versions["libpng"], modules / graphics / "image_formats/pnglib/LICENSE"),
    ("jpeglib", versions["jpeglib"], jpeg()),
    ("libwebp", versions["libwebp"], modules / graphics / "image_formats/libwebp/COPYING"),
    ("FLAC", versions["FLAC"], modules / codecs / "flac/Flac Licence.txt"),
    ("libogg", versions["libogg"], modules / codecs / "ogg/COPYING"),
    ("libvorbis", versions["libvorbis"], modules / codecs / "vorbis/COPYING"),
    ("Opus", versions["Opus"], modules / codecs / "opus/opus/COPYING"),
    ("opusfile", versions["opusfile"], modules / codecs / "opus/opusfile/COPYING"),
    ("libopusenc", versions["libopusenc"], modules / codecs / "opus/libopusenc/COPYING"),
]
line = "=" * 78
out = ["OK Crooner contains the following third-party software. OK Crooner itself is\nlicensed under the GNU Affero General Public License, version 3: see LICENSE.txt.\n",
       "VST is a registered trademark of Steinberg Media Technologies GmbH.\n", "Contents:\n" + "".join(f"  {n} {v}".rstrip() + "\n" for n, v, _ in parts)]
for name, version, source in parts:
    text = source if isinstance(source, str) else source.read_bytes().decode("utf-8", "replace")
    out.append(f"{line}\n{name} {version}".rstrip() + f"\n{line}\n\n" + text.replace("\r\n", "\n").strip() + "\n")
target = root / "licenses/THIRD_PARTY_LICENSES.txt"
target.write_text("\n".join(out), "utf-8", newline="\n")
print(target, len(parts), "parts")
