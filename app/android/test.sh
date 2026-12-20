#!/bin/bash
# Runs every test of the Android app: on this computer, and in an emulator against the fake
# frame. It finds Java and the Android SDK by itself and installs nothing.
#
#   ./test.sh              everything
#   ./test.sh --computer   only what runs without an emulator
#   ./test.sh --release    only the file that people install, in the emulator
#   ./test.sh AwayTest     only these tests in the emulator. Several with a comma: AwayTest,ShareTest
#
# It uses an emulator of its own, called photoframe_test, and makes it from a system image
# that is already there. Other emulators and phones are left alone.
set -euo pipefail
cd "$(dirname "$0")"

AVD=photoframe_test
WORK="$(mktemp -d)"
STARTED_EMULATOR=
FRAME=
COMPUTER=

stop() {
  echo "STOPPED: $*" >&2
  exit 1
}

tidy() {
  [ -z "$COMPUTER" ] || kill "$COMPUTER" 2>/dev/null || true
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

python3 make_icon.py --check

if [ "${1:-}" = "--computer" ]; then
  ./gradlew -q :framekit:test :app:lintDebug
  echo "Android: the tests on this computer passed. Nothing was tried in an emulator."
  exit 0
fi

echo "== On this computer"
case "${1:-}" in
  "") ./gradlew -q :app:assembleDebug :app:assembleDebugAndroidTest :app:assembleRelease ;;
  --release) ./gradlew -q :app:assembleRelease ;;
  *) ./gradlew -q :app:assembleDebug :app:assembleDebugAndroidTest ;;
esac
if [ -z "${1:-}" ]; then
  ./gradlew -q :framekit:test :app:lintDebug >"$WORK/computer.log" 2>&1 &
  COMPUTER=$!
fi

# --- The emulator ---

# The tests of the iPhone app take the same lock, because a simulator and an emulator together
# are too much for one Mac. It is held until this script ends. The programs below get 9>&-, so
# that none of them can hold it longer.
"$ADB" start-server >/dev/null 2>&1
exec 9>"$(getconf DARWIN_USER_TEMP_DIR 2>/dev/null || echo "${TMPDIR:-/tmp}/")photoframe-screens.lock"
if ! python3 -c 'import fcntl; fcntl.flock(9, fcntl.LOCK_EX | fcntl.LOCK_NB)' 2>/dev/null; then
  echo "== Another run is testing screens on this computer. Waiting until it is done"
  python3 -c 'import fcntl; fcntl.flock(9, fcntl.LOCK_EX)'
fi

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
  "$sdk/emulator/emulator" -avd "$AVD" -port "$port" -no-window -no-audio -no-boot-anim -no-snapshot-save >"$WORK/emulator.log" 2>&1 9>&- &
  STARTED_EMULATOR="$serial"
fi

tries=0
until [ "$("$ADB" -s "$serial" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ]; do
  tries=$((tries + 1))
  [ "$tries" -lt 180 ] || { tail -5 "$WORK/emulator.log" 2>/dev/null; stop "The emulator did not start in 3 minutes."; }
  sleep 1
done

# --- The fake frame ---

PYTHONUNBUFFERED=1 python3 ../fake-frame/fake_frame.py --port 0 --no-announce --code 123456 --card "$WORK/card" \
  --mailbox 0 --mailbox-password "only for these tests" --check-every 3600 >"$WORK/frame.log" 2>&1 9>&- &
FRAME=$!
tries=0
until grep -q "Fake frame ready at" "$WORK/frame.log" && grep -q "Fake mailbox ready at" "$WORK/frame.log"; do
  tries=$((tries + 1))
  [ "$tries" -lt 50 ] || { cat "$WORK/frame.log"; stop "The fake frame did not start."; }
  sleep 0.2
done
port_of() { sed -n "s/.*$1 ready at http:\/\/127\.0\.0\.1:\([0-9]*\).*/\1/p" "$WORK/frame.log" | head -1; }
frame_port="$(port_of 'Fake frame')"
mailbox_port="$(port_of 'Fake mailbox')"

# --- The file that people install ---

# The app is called the same as the debug version, so this comes first and leaves nothing behind.
if [ -z "${1:-}" ] || [ "$1" = "--release" ]; then
  echo "== The file to install, in the emulator $serial"
  python3 release_test.py "$ADB" "$serial" "$frame_port" "$mailbox_port" app/build/outputs/apk/release/app-release.apk
  if [ -n "${1:-}" ]; then exit 0; fi
fi

# --- The tests ---

only="com.example.photoframe.${1:-}"
only="${only//,/,com.example.photoframe.}"
echo "== In the emulator $serial, with the fake frame on port $frame_port"
"$ADB" -s "$serial" install -r -t app/build/outputs/apk/debug/app-debug.apk >/dev/null
"$ADB" -s "$serial" install -r -t app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk >/dev/null
"$ADB" -s "$serial" shell pm clear io.github.elreycra.sdphotoframe >/dev/null
# Android's question about notes would cover the app in the first test.
"$ADB" -s "$serial" shell pm grant io.github.elreycra.sdphotoframe android.permission.POST_NOTIFICATIONS
"$ADB" -s "$serial" shell settings put global animator_duration_scale 0
"$ADB" -s "$serial" shell am instrument -w -e frame "10.0.2.2:$frame_port" -e mailbox "10.0.2.2:$mailbox_port" \
  ${1:+-e class "$only"} \
  io.github.elreycra.sdphotoframe.test/androidx.test.runner.AndroidJUnitRunner | tee "$WORK/tests.log"
# The command above always says that it went well, so its words are what counts.
grep -q "^OK (" "$WORK/tests.log" || stop "Tests failed in the emulator."

if [ -n "${1:-}" ]; then
  echo "Android: $1 passed in the emulator. The other tests did not run."
  exit 0
fi
wait "$COMPUTER" || { cat "$WORK/computer.log"; stop "Tests or lint on this computer failed."; }
echo "Android: everything passed, on this computer and in an emulator. Nothing was tried on a real phone."
