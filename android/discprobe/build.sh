#!/usr/bin/env bash
# Build the disc probe (the test app of org.bof3x.app.Bof3xDisc) and its
# provider app with the SDK's tools alone - javac, d8, aapt2, zipalign,
# apksigner - so that the game's Gradle build is not touched. Bof3xDisc.java
# is compiled in from android/app/src/main/java, as the game compiles it.
#
#   ANDROID_HOME=<sdk> bash android/discprobe/build.sh [OUT]
#
# OUT (default build-android/discprobe) receives discprobe.apk,
# discprobe-prov.apk and a throwaway signing key made on the first build. The
# build tools and platform are android/gradle.properties'. Wants a JDK 17 or
# later on PATH, and python.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
out="${1:-$root/build-android/discprobe}"
: "${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
prop() { sed -nE "s/^$1=(.*)$/\1/p" "$root/android/gradle.properties" | tr -d '\r'; }
bt="$ANDROID_HOME/build-tools/$(prop bof3x.buildTools)"
jar="$ANDROID_HOME/platforms/android-$(prop bof3x.compileSdk)/android.jar"
minsdk="$(prop bof3x.minSdk)"
ext=""
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) ext=".bat" ;; esac
exe=""
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) exe=".exe" ;; esac
[ -f "$jar" ] || { echo "Fatal: no $jar" >&2; exit 1; }
mkdir -p "$out"
key="$out/key.jks"
[ -f "$key" ] || keytool -genkeypair -keystore "$key" -storepass discprobe -keypass discprobe -alias p \
    -keyalg RSA -keysize 2048 -validity 3650 -dname CN=discprobe >/dev/null 2>&1

build() {  # NAME MANIFEST SOURCE-DIR...
    local name=$1 manifest=$2
    shift 2
    local w="$out/$name.work"
    rm -rf "$w"
    mkdir -p "$w/classes" "$w/dex"
    # -Xlint so that a warning in Bof3xDisc shows; -Werror keeps the build honest.
    javac -Xlint:all -Xlint:-options -Werror --release 8 -cp "$jar" -d "$w/classes" $(find "$@" -name '*.java')
    "$bt/d8$ext" --lib "$jar" --min-api "$minsdk" --output "$w/dex" $(find "$w/classes" -name '*.class')
    "$bt/aapt2$exe" link -I "$jar" --manifest "$manifest" -o "$w/base.apk"
    python - "$w" <<'EOF'
import os, shutil, sys, zipfile
w = sys.argv[1]
shutil.copy(os.path.join(w, "base.apk"), os.path.join(w, "u.apk"))
with zipfile.ZipFile(os.path.join(w, "u.apk"), "a") as z:
    z.write(os.path.join(w, "dex", "classes.dex"), "classes.dex")
EOF
    "$bt/zipalign$exe" -f -p 4 "$w/u.apk" "$w/a.apk"
    "$bt/apksigner$ext" sign --ks "$key" --ks-pass pass:discprobe --out "$out/$name.apk" "$w/a.apk"
    rm -rf "$w"
    echo "built $out/$name.apk"
}
build discprobe "$here/AndroidManifest.xml" "$here/src" "$root/android/app/src/main/java/org/bof3x/app/Bof3xDisc.java"
build discprobe-prov "$here/prov/AndroidManifest.xml" "$here/prov/src"
