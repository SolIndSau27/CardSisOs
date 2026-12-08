#!/usr/bin/env bash
# © 2026 Soluciones Saucedo — Compila el renderizador de capturas para PC.
# Requiere haber compilado el firmware una vez (para descargar M5GFX).
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
GFX="$ROOT/.pio/libdeps/cardputer/M5GFX/src"
OUT="${1:-$ROOT/tools/preview/out}"
mkdir -p "$OUT" "$ROOT/.pio/preview"
SRCS=(
  "$GFX/lgfx/v1/lgfx_v1.cpp" "$GFX/lgfx/v1/LGFXBase.cpp" "$GFX/lgfx/v1/lgfx_fonts.cpp"
  "$GFX/lgfx/v1/lgfx_v1_platforms.cpp" "$GFX/lgfx/v1/lgfx_v1_panel.cpp"
  "$ROOT/src/ui/Text.cpp" "$ROOT/src/ui/Logo.cpp" "$ROOT/src/ui/Icons.cpp"
  "$ROOT/src/ui/Splash.cpp" "$ROOT/src/ui/Taskbar.cpp"
  "$ROOT/src/ui/Toast.cpp" "$ROOT/src/ui/Anim.cpp" "$ROOT/src/ui/Wallpaper.cpp" "$ROOT/src/ui/StartMenu.cpp"
  "$ROOT/src/apps/AppRegistry.cpp" "$ROOT/src/apps/About/AboutApp.cpp" "$ROOT/src/apps/Settings/SettingsApp.cpp"
  "$ROOT/src/apps/Accordion/AccordionApp.cpp" "$ROOT/src/audio/Synth.cpp"
  "$ROOT/src/apps/Calculator/CalculatorApp.cpp" "$ROOT/src/ui/LineEdit.cpp"
  "$ROOT/src/apps/NetMonitor/NetMonitorApp.cpp"
  "$ROOT/src/core/WindowManager.cpp"
  "$ROOT/tools/preview/hal_native.cpp" "$ROOT/tools/preview/preview.cpp"
)
# Fuentes en C de LovyanGFX (decodificadores de imagen, QR, fuentes efont).
OBJ="$ROOT/.pio/preview/obj"; mkdir -p "$OBJ"
if [ ! -f "$OBJ/.done" ]; then
  find "$GFX" -name "*.c" | while read -r c; do
    gcc -O1 -w -DLGFX_LINUX_FB -I"$GFX" -c "$c" -o "$OBJ/$(echo "$c" | md5sum | cut -c1-12).o"
  done
  touch "$OBJ/.done"
fi
g++ -std=c++17 -O1 -w -DLGFX_LINUX_FB -I"$ROOT/tools/preview/stubs" -I"$GFX" -I"$ROOT/src" \
    "${SRCS[@]}" "$OBJ"/*.o -lpthread -o "$ROOT/.pio/preview/preview"
"$ROOT/.pio/preview/preview" "$OUT"
for f in "$OUT"/*.ppm; do
  python3 -c "import sys;from PIL import Image;im=Image.open(sys.argv[1]);im.resize((im.width*3,im.height*3),Image.NEAREST).save(sys.argv[1][:-4]+'.png')" "$f" && rm "$f"
done
echo "Capturas en $OUT"
