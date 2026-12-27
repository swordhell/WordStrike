#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$DIR/.." && pwd)"

SDK="${ANDROID_HOME:-/opt/homebrew/share/android-commandlinetools}"
BUILD_TOOLS="$SDK/build-tools/35.0.0"
PLATFORM_JAR="$SDK/platforms/android-35/android.jar"

AAPT2="$BUILD_TOOLS/aapt2"
D8="$BUILD_TOOLS/d8"
ZIPALIGN="$BUILD_TOOLS/zipalign"
APKSIGNER="$BUILD_TOOLS/apksigner"

BUILD="$DIR/build"
ASSETS="$DIR/assets"
DIST="$DIR/dist"
KEYSTORE="$DIR/debug.keystore"

rm -rf "$BUILD" "$ASSETS"
mkdir -p "$BUILD/res_flat" "$BUILD/gen" "$BUILD/classes" "$BUILD/dex" "$ASSETS" "$DIST"

# 1. Prepare standalone math assets (math.html as home + trig.html with bottom tab bar)
python3 - "$ROOT" "$ASSETS" <<'PY'
import sys, pathlib
root, assets = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])

nav_css = """
<style>
  body { padding-bottom: 76px !important; }
  .app-nav {
    position: fixed; left: 0; right: 0; bottom: 0; z-index: 999;
    display: flex; background: rgba(11, 18, 32, 0.96);
    border-top: 1px solid rgba(148, 185, 255, 0.22);
    padding: 6px 12px calc(6px + env(safe-area-inset-bottom));
    gap: 10px;
  }
  .app-nav a {
    flex: 1; text-align: center; text-decoration: none;
    color: #94a8cc; font-size: 14px; font-weight: 700;
    padding: 9px 8px; border-radius: 12px;
    background: rgba(255, 255, 255, 0.04);
    border: 1px solid transparent;
  }
  .app-nav a.on {
    color: #04101d;
    background: linear-gradient(135deg, #38e8ff, #818cf8);
  }
</style>
"""

def inject_nav(html, active):
    bar = f"""{nav_css}
<nav class="app-nav">
  <a href="math.html" class="{'on' if active == 'math' else ''}">🧮 竖式乘法</a>
  <a href="trig.html" class="{'on' if active == 'trig' else ''}">🎡 三角函数</a>
</nav>
</body>"""
    return html.replace("</body>", bar, 1)

math_html = (root / "math.html").read_text(encoding="utf-8")
math_html = math_html.replace(
    '<a class="btn" href="index.html">⌨️ 返回打字游戏</a>',
    '<a class="btn" href="trig.html">🎡 三角函数课堂</a>'
)
(assets / "math.html").write_text(inject_nav(math_html, "math"), encoding="utf-8")

trig_html = (root / "trig.html").read_text(encoding="utf-8")
trig_html = trig_html.replace(
    '<a class="btn gold" href="trig_lesson.ggb" download="trig_lesson.ggb">📐 下载 GeoGebra 课件 (.ggb)</a>\n      ',
    ''
).replace(
    '<a class="btn" href="index.html">⌨️ 打字训练</a>',
    ''
)
(assets / "trig.html").write_text(inject_nav(trig_html, "trig"), encoding="utf-8")
PY

# 2. Compile Android resources
"$AAPT2" compile --dir "$DIR/res" -o "$BUILD/res_flat/res.zip"
"$AAPT2" link \
  -o "$BUILD/base.apk" \
  -I "$PLATFORM_JAR" \
  --manifest "$DIR/AndroidManifest.xml" \
  --java "$BUILD/gen" \
  -A "$ASSETS" \
  "$BUILD/res_flat/res.zip"

# 3. Compile Java -> classes -> DEX
javac --release 11 -cp "$PLATFORM_JAR" -d "$BUILD/classes" \
  "$DIR/src/com/swordhell/learnmath/MainActivity.java" \
  "$BUILD/gen/com/swordhell/learnmath/R.java"

"$D8" --min-api 24 --lib "$PLATFORM_JAR" --output "$BUILD/dex" \
  $(find "$BUILD/classes" -name "*.class")

# 4. Pack classes.dex into APK
cp "$BUILD/base.apk" "$BUILD/unaligned.apk"
(cd "$BUILD/dex" && zip -q -u "$BUILD/unaligned.apk" classes.dex)

# 5. Zipalign
"$ZIPALIGN" -f -p 4 "$BUILD/unaligned.apk" "$BUILD/aligned.apk"

# 6. Generate local signing keystore if missing & sign APK
if [ ! -f "$KEYSTORE" ]; then
  keytool -genkeypair -v \
    -keystore "$KEYSTORE" \
    -storepass android -keypass android \
    -alias learnmath \
    -keyalg RSA -keysize 2048 -validity 10000 \
    -dname "CN=LearnMath, OU=WordStrike, O=Home, L=Local, ST=Local, C=CN" >/dev/null 2>&1
fi

OUT_APK="$DIST/学习数学.apk"
"$APKSIGNER" sign \
  --ks "$KEYSTORE" \
  --ks-pass pass:android \
  --key-pass pass:android \
  --ks-key-alias learnmath \
  --out "$OUT_APK" \
  "$BUILD/aligned.apk"

"$APKSIGNER" verify --verbose "$OUT_APK" >/dev/null
echo "Built & verified: $OUT_APK ($(du -h "$OUT_APK" | awk '{print $1}'))"
