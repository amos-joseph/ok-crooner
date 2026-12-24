#!/usr/bin/env bash
# Linux: run the engine tests, the VST3 host test and pluginval side by side.
#   tools/check-plugin.sh <build dir configured with -DRETROVOX_PLUGIN=ON> [path to pluginval]
set -uo pipefail
build="${1:?build directory}"; pv="${2:-}"
vst="$build/plugin/RetroVox_artefacts/Release/VST3/OK Crooner.vst3"
log="$(mktemp -d)"; export DISPLAY=:97
Xvfb :97 -screen 0 1280x800x24 >/dev/null 2>&1 & x=$!
trap 'kill $x 2>/dev/null' EXIT
sleep 0.5
ctest --test-dir "$build" -j 6 --output-on-failure > "$log/ctest" 2>&1 & jobs=($!)
if [ -n "$pv" ]; then
  timeout 120 "$pv" validate "$vst" --strictness-level 10 > "$log/pluginval" 2>&1 & jobs+=($!)
fi
bad=0; for j in "${jobs[@]}"; do wait "$j" || bad=1; done
grep -E "FAIL|\*\*\*|tests passed" "$log/ctest"
[ -n "$pv" ] && tail -n 2 "$log/pluginval"
[ $bad = 0 ] && echo "all checks passed" || echo "FAILED, see $log"
exit $bad
