# Building on Windows

To use the plugin, see the [guide](guide.md). This page is for building it from source.

## Build

You need Visual Studio with the "Desktop development with C++" workload, and Git.

1. Open PowerShell in the project folder. (In File Explorer, open the folder, type `powershell` in the address bar and press Enter.)
2. Run:

       powershell -ExecutionPolicy Bypass -File .\build-windows.ps1

The first run downloads JUCE and compiles all of it. Later runs only rebuild what changed. The script runs the tests, then copies `OK Crooner.vst3` to `Documents\VST3`. Close Live before running it again, because Live keeps the plugin file open.

Then follow the [guide](guide.md) from "Turn on the folder in Live".

## Make a release

1. Commit everything. The script refuses to package uncommitted changes, because the download names the exact source it was built from.
2. Run:

       powershell -ExecutionPolicy Bypass -File .\build-windows.ps1 -Release

   This builds, tests, and writes `dist\OK-Crooner-<version>-Windows.zip`. It also prints the file's SHA-256.
3. Unzip it somewhere new and try the plugin from there.
4. On GitHub, open Releases > Draft a new release. Create the tag `v<version>` on the commit that was built, and attach the zip.

After changing `docs/guide.md` or its pictures, run `python3 tools/make-guide.py`. After changing the JUCE version, run `python3 tools/make-notices.py <JUCE folder>`.
