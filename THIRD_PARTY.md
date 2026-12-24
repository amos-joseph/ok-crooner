# Third-party material

| What | Where | Version | License |
|---|---|---|---|
| CMU Pronouncing Dictionary | `data/cmudict.dict` | `74790861` | BSD-style, `third_party/cmudict/LICENSE` |
| Flite letter-to-sound model for CMU lexicon | `third_party/flite_lts/` | `6c9f20dc` | BSD-style, `third_party/flite_lts/COPYING` |
| JUCE (plugin only, downloaded at build time) | not in the repository | 9.0.7 | AGPL-3.0 option; includes the VST3 SDK, MIT |
| JSON for Modern C++ (command-line tool only) | `third_party/nlohmann/` | 3.11.3 | MIT, `third_party/nlohmann/LICENSE.MIT` |

The Flite files are unmodified. `third_party/flite_lts/shim/` holds small replacement headers written for this project so the tables compile without the rest of Flite.

Binary releases must include `licenses/THIRD_PARTY_LICENSES.txt`, which holds these notices and those of the libraries inside JUCE. `tools/make-notices.py` writes it, and `tools/package-windows.ps1` puts it in the download.

No code or tables come from SoLoud, eSpeak NG, NV Speech Player, SAM, DECtalk or Apple. The formant targets start from the tables published in D. H. Klatt, "Software for a cascade/parallel formant synthesizer", J. Acoust. Soc. Am. 67 (1980). klatt-syn (MIT) was read as a design reference; none of its code is used.
