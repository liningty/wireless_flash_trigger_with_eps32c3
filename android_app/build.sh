#!/bin/sh
set -eu

product=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-"$product/.sdk"}}
platform="$sdk/platforms/android-35/android.jar"
tools="$sdk/build-tools/35.0.0"
if [ ! -r "$platform" ] || [ ! -x "$tools/aapt2" ]; then
    printf '%s\n' "需要 Android SDK Platform 35 与 Build Tools 35.0.0。设置 ANDROID_SDK_ROOT 后重试。" >&2
    exit 1
fi

mkdir -p "$product/build" "$product/.signing"
scratch=$(mktemp -d "$product/build/tmp.XXXXXX")
trap 'rm -rf "$scratch"' EXIT
mkdir -p "$scratch/classes" "$scratch/dex"
src="$product/src/main"

"$tools/aapt2" compile --dir "$src/res" -o "$scratch/res.zip"
"$tools/aapt2" link -I "$platform" --manifest "$src/AndroidManifest.xml" \
    -o "$scratch/resources.apk" "$scratch/res.zip"
find "$src/java" -name '*.java' -print | sed 's/^/"/;s/$/"/' > "$scratch/sources"
"${JAVA_HOME:+$JAVA_HOME/bin/}javac" --release 8 -encoding UTF-8 -classpath "$platform" \
    -d "$scratch/classes" "@$scratch/sources"
"${JAVA_HOME:+$JAVA_HOME/bin/}jar" cf "$scratch/code.jar" -C "$scratch/classes" .
"$tools/d8" --min-api 31 --lib "$platform" --output "$scratch/dex" "$scratch/code.jar"
(cd "$scratch/dex" && zip -q "$scratch/resources.apk" classes.dex)
"$tools/zipalign" -f 4 "$scratch/resources.apk" "$scratch/aligned.apk"

key="$product/.signing/local-debug.jks"
if [ ! -f "$key" ]; then
    "${JAVA_HOME:+$JAVA_HOME/bin/}keytool" -genkeypair -keystore "$key" -storetype JKS \
        -storepass android -keypass android -alias flashdebug -keyalg RSA -keysize 2048 \
        -validity 10000 -dname 'CN=Yinshanqi Local Debug'
fi
"$tools/apksigner" sign --ks "$key" --ks-key-alias flashdebug \
    --ks-pass pass:android --key-pass pass:android \
    --out "$scratch/Yinshanqi.apk" "$scratch/aligned.apk"
"$tools/apksigner" verify --verbose "$scratch/Yinshanqi.apk"
mv "$scratch/Yinshanqi.apk" "$product/build/Yinshanqi.apk"
printf '%s\n' "$product/build/Yinshanqi.apk"
