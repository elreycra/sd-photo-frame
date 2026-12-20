#!/bin/bash
# Runs every test of the Android app: on this computer, and in an emulator against the fake
# frame. It finds Java and the Android SDK by itself and installs nothing.
#
#   ./test.sh              everything
#   ./test.sh --computer   only what runs without an emulator
#
# It uses an emulator of its own, called photoframe_test, and makes it from a system image
# that is already there. Other emulators and phones are left alone.
set -euo pipefail
cd "$(dirname "$0")"

AVD=photoframe_test
WORK="$(mktemp -d)"
STARTED_EMULATOR=
FRAME=

stop() {
  echo "STOPPED: $*" >&2
  exit 1
}

tidy() {
  [ -z "$FRAME" ] || kill "$FRAME" 2>/dev/null || true
  [ -z "$STARTED_EMULATOR" ] || "$ADB" -s "$STARTED_EMULATOR" emu kill >/dev/null 2>&1 || true
  rm -rf "$WORK"
}
trap tidy EXIT

# --- Java and the SDK ---

for java in "${JAVA_HOME:-}" "/Applications/Android Studio.app/Contents/jbr/Contents/Home" \
  "$HOME/Applications/Android Studio.app/Contents/jbr/Contents/Home" /opt/android-studio/jbr "$(/usr/libexec/java_home -v 17+ 2>/dev/null || true)"; do
  if [ -n "$java" ] && [ -x "$java/bin/java" ]; then break; fi
  java=
done
[ -n "$java" ] || stop "Java was not found. Set JAVA_HOME."
export JAVA_HOME="$java"

for sdk in "${ANDROID_HOME:-}" "${ANDROID_SDK_ROOT:-}" "$HOME/Library/Android/sdk" "$HOME/Android/Sdk"; do
  if [ -n "$sdk" ] && [ -d "$sdk/platform-tools" ]; then break; fi
  sdk=
done
[ -n "$sdk" ] || stop "The Android SDK was not found. Set ANDROID_HOME."
export ANDROID_HOME="$sdk"
ADB="$sdk/platform-tools/adb"
command -v python3 >/dev/null || stop "python3 was not found. The fake frame needs it."

if [ "${1:-}" = "--computer" ]; then
  ./gradlew -q :framekit:test :app:lintDebug
  echo "Android: the tests on this computer passed. Nothing was tried in an emulator."
  exit 0
fi

# --- The emulator starts while the app is being built ---

serial=
for one in $("$ADB" devices | awk '/^emulator-.*device$/ {print $1}'); do
  if [ "$("$ADB" -s "$one" emu avd name 2>/dev/null | head -1 | tr -d '\r')" = "$AVD" ]; then serial="$one"; fi
done
if [ -z "$serial" ]; then
  if ! "$sdk/emulator/emulator" -list-avds | grep -qx "$AVD"; then
    image="$(cd "$sdk" && find system-images -name source.properties 2>/dev/null | sort | tail -1)"
    [ -n "$image" ] || stop "There is no emulator image in $sdk. Add one in Android Studio."
    echo "== Making the emulator $AVD"
    echo no | "$sdk/cmdline-tools/latest/bin/avdmanager" create avd -n "$AVD" -k "$(dirname "$image" | tr / ';')" -d pixel_7 >/dev/null
  fi
  port=5580
  while "$ADB" devices | grep -q "emulator-$port" || nc -z 127.0.0.1 "$port" 2>/dev/null; do port=$((port + 2)); done
  serial="emulator-$port"
  echo "== Starting the emulator"
  "$sdk/emulator/emulator" -avd "$AVD" -port "$port" -no-window -no-audio -no-boot-anim -no-snapshot-save >"$WORK/emulator.log" 2>&1 &
  STARTED_EMULATOR="$serial"
fi

echo "== On this computer"
./gradlew -q :framekit:test :app:assembleDebug :app:assembleDebugAndroidTest

tries=0
until [ "$("$ADB" -s "$serial" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ]; do
  tries=$((tries + 1))
  [ "$tries" -lt 180 ] || { tail -5 "$WORK/emulator.log" 2>/dev/null; stop "The emulator did not start in 3 minutes."; }
  sleep 1
done

# --- The fake frame ---

PYTHONUNBUFFERED=1 python3 ../fake-frame/fake_frame.py --port 0 --no-announce --code 123456 --card "$WORK/card" >"$WORK/frame.log" 2>&1 &
FRAME=$!
tries=0
until grep -q "ready at" "$WORK/frame.log"; do
  tries=$((tries + 1))
  [ "$tries" -lt 50 ] || { cat "$WORK/frame.log"; stop "The fake frame did not start."; }
  sleep 0.2
done
frame_port="$(sed -n 's/.*ready at http:\/\/127\.0\.0\.1:\([0-9]*\).*/\1/p' "$WORK/frame.log" | head -1)"

# --- In the emulator, with lint at the same time ---

echo "== In the emulator $serial, with the fake frame on port $frame_port"
./gradlew -q :app:lintDebug >"$WORK/lint.log" 2>&1 &
lint=$!
"$ADB" -s "$serial" install -r -t app/build/outputs/apk/debug/app-debug.apk >/dev/null
"$ADB" -s "$serial" install -r -t app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk >/dev/null
"$ADB" -s "$serial" shell pm clear io.github.elreycra.sdphotoframe >/dev/null
"$ADB" -s "$serial" shell settings put global animator_duration_scale 0
"$ADB" -s "$serial" shell am instrument -w -e frame "10.0.2.2:$frame_port" \
  io.github.elreycra.sdphotoframe.test/androidx.test.runner.AndroidJUnitRunner | tee "$WORK/tests.log"
# The command above always says that it went well, so its words are what counts.
grep -q "^OK (" "$WORK/tests.log" || stop "Tests failed in the emulator."

echo "== Lint"
wait "$lint" || { cat "$WORK/lint.log"; stop "Lint found mistakes."; }
echo "Android: everything passed, on this computer and in an emulator. Nothing was tried on a real phone."
