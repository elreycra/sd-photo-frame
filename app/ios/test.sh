#!/bin/bash
# Runs every test of the iPhone app: FrameKit on this Mac, then the screens in simulators.
#
#   ./test.sh           everything
#   ./test.sh kit       only FrameKit, about 10 seconds
#   ./test.sh screens   only the screens
#
# The screens run on two simulators of their own, made for this run and deleted after it:
# a normal phone on the newest system, and the smallest phone on the oldest one.
# KEEP_PHONES=1 uses two that stay, which makes the next run much quicker.
#
# Only one run at a time uses simulators on this Mac. The Android app's tests take the same lock,
# because a simulator and an emulator together are too much. The second one waits.
set -euo pipefail
cd "$(dirname "$0")"
what=${1:-all}
out=$(mktemp -d "${TMPDIR:-/tmp}/photoframe-test.XXXXXX")
made=() ; running=()

clean() {
  status=$?
  for p in ${running[@]+"${running[@]}"}; do kill "$p" 2>/dev/null || true; done
  for d in ${made[@]+"${made[@]}"}; do xcrun simctl delete "$d" >/dev/null 2>&1 || true; done
  if [ $status = 0 ]; then rm -rf "$out"; else echo "FAILED. Logs and screenshots: $out"; fi
}
trap clean EXIT

if [ "$what" != screens ]; then
  echo "-- FrameKit"
  (cd FrameKit && swift test --parallel > "$out/kit.txt" 2>&1) || { grep -E "error:|failed" "$out/kit.txt" | head -40; exit 1; }
  grep -cE "^\[[0-9]+/[0-9]+\] Testing" "$out/kit.txt" | sed 's/$/ tests passed/'
fi
[ "$what" = kit ] && exit 0

# A normal phone on the newest installed system that has one, and the smallest on the oldest.
runtimes=$(xcrun simctl list runtimes available -j | python3 -c '
import json, sys
found = [r for r in json.load(sys.stdin)["runtimes"] if r["platform"] == "iOS" and int(r["version"].split(".")[0]) >= 17]
found.sort(key=lambda r: [int(x) for x in r["version"].split(".")])
def phones(r, fits):
    fit = [d for d in r["supportedDeviceTypes"] if d["productFamily"] == "iPhone" and fits(d["name"])]
    return [d["identifier"] for d in sorted(fit, key=lambda d: int("0" + "".join(filter(str.isdigit, d["name"]))))]
new = [(r, p) for r in found for p in phones(r, lambda n: n.endswith(" Pro"))[-1:]]
old = [(r, p) for r in found for p in phones(r, lambda n: "SE (3rd" in n)[:1]]
for r, phone in new[-1:] + old[:1]:
    print(r["identifier"], phone)')
[ -n "$runtimes" ] || { echo "No iOS simulator of version 17 or later is installed."; exit 1; }

# Both locks are held until this script ends, also when it is stopped. The programs below get
# 8>&- 9>&-, so that none of them can hold one longer.
hold() {
  python3 -c "import fcntl; fcntl.flock($1, fcntl.LOCK_EX | fcntl.LOCK_NB)" 2>/dev/null && return
  echo "-- Another run is $2. Waiting until it is done"
  python3 -c "import fcntl; fcntl.flock($1, fcntl.LOCK_EX)"
}
mkdir -p DerivedData
exec 8> DerivedData/run.lock
hold 8 "using the app built in this folder"

echo "-- Building the app"
xcodebuild build-for-testing -project PhotoFrame.xcodeproj -scheme PhotoFrame -destination 'generic/platform=iOS Simulator' \
  -derivedDataPath DerivedData > "$out/build.txt" 2>&1 8>&- || { grep -E "error" "$out/build.txt" | sort -u | head -20; exit 1; }

exec 9> "$(getconf DARWIN_USER_TEMP_DIR)photoframe-screens.lock"
hold 9 "testing screens on this Mac"

echo "-- Screens"
# Two phones at a time. More would be quicker, but starting new simulators is heavy work
# and slowed down everything else on this Mac.
jobs=() ; n=0 ; password="only for these tests"
# The first phone also tries to find its frame by itself, so that one is announced. Not when
# somebody else's fake frame is announced too, because then the app rightly asks which one.
dns-sd -B _photoframe._tcp local > "$out/announced.txt" 2>&1 8>&- 9>&- & browsing=$!
sleep 3 ; kill $browsing ; wait $browsing 2>/dev/null || true
alone=1
if grep -q " Add " "$out/announced.txt"; then alone=0 ; echo "   Another fake frame is announced, so finding one by itself is NOT tested. Stop it and run this again."; fi
while read -r runtime type; do
  n=$((n + 1))
  if [ -n "${KEEP_PHONES:-}" ]; then
    name="Photo Frame kept $n"
    phone=$(xcrun simctl list devices available | sed -nE "s/^ *$name \(([0-9A-F-]{36})\).*/\1/p" | head -1)
    [ -n "$phone" ] || phone=$(xcrun simctl create "$name" "$type" "$runtime")
  else
    # A name of this run only, and only what this run made is deleted.
    phone=$(xcrun simctl create "Photo Frame test ${out##*.} $n" "$type" "$runtime")
    made+=("$phone")
  fi
  mkdir -p "$out/frame-$n"
  quiet=--no-announce
  if [ $n = 1 ] && [ $alone = 1 ]; then quiet= ; fi
  python3 ../fake-frame/fake_frame.py --port 0 $quiet --code 123456 --card "$out/frame-$n/card" \
    --mailbox 0 --mailbox-password "$password" --check-every 3600 > "$out/frame-$n.txt" 2>&1 8>&- 9>&- &
  running+=($!)
  for _ in $(seq 50); do grep -q "Its password" "$out/frame-$n.txt" && break; sleep 0.1; done
  port=$(sed -n 's/^Fake frame ready at .*://p' "$out/frame-$n.txt")
  mailbox=$(sed -nE 's/^Fake mailbox ready at http:..[0-9.]+:([0-9]+),.*/\1/p' "$out/frame-$n.txt")
  xcrun simctl bootstatus "$phone" -b > /dev/null 8>&- 9>&-
  TEST_RUNNER_FRAME_ANNOUNCED=$([ -z "$quiet" ] && echo 1 || echo 0) TEST_RUNNER_FRAME_PORT=$port TEST_RUNNER_MAILBOX_PORT=$mailbox TEST_RUNNER_MAILBOX_PASSWORD="$password" \
    xcodebuild test-without-building -project PhotoFrame.xcodeproj -scheme PhotoFrame -destination "id=$phone" \
    -derivedDataPath DerivedData -collect-test-diagnostics never -resultBundlePath "$out/screens-$n.xcresult" > "$out/screens-$n.txt" 2>&1 8>&- 9>&- &
  jobs+=($!)
  echo "   $n: ${type##*.} on ${runtime##*.}"
done <<< "$runtimes"

bad=0 ; n=0
for j in "${jobs[@]}"; do
  n=$((n + 1))
  wait "$j" || bad=1
  grep -E "^Test Case .*(passed|failed|skipped)|error:" "$out/screens-$n.txt" | sed -E "s#^/.*/PhotoFrameUITests/##; s/^/   $n: /" || true
done
[ -n "${KEEP_RESULTS:-}" ] && { mkdir -p "$KEEP_RESULTS"; cp -R "$out"/screens-* "$KEEP_RESULTS/"; }
[ $bad = 0 ] || exit 1
echo "The iPhone app passed on a Mac and in simulators. Nothing was tried on a real iPhone."
