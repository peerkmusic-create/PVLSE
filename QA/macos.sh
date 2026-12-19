#!/bin/bash
set -euo pipefail
build=${1:?Pass the absolute build directory}
app="$build/PVLSE_artefacts/Release/PVLSE.app"
probe="$build/AutomationProbe_artefacts/Release/VST3/PVLSE Automation Probe.vst3"
codesign --force --sign - "$probe"
root=$(mktemp -d "$build/qa.XXXXXX")
echo "Reports: $root"
for test in CIRCUIT_ONLY EXPORT_ONLY PLAY_START; do
  out="$root/$test"
  mkdir -p "$out/home/Library/Caches"
  if ! env HOME="$out/home" CFFIXED_USER_HOME="$out/home" "PVLSE_QA_$test=1" PVLSE_QA_VST3="$probe" \
      "$app/Contents/MacOS/PVLSE" --qa-headless "$out" >"$out/run.log" 2>&1; then
    cat "$out/run.log" >&2
    cat "$out/validation.txt" >&2 || true
    exit 1
  fi
  grep -q '^PASS ' "$out/validation.txt"
  cat "$out/validation.txt"
  echo
done
test -s "$root/EXPORT_ONLY/master-VST3-automatizado.wav"
