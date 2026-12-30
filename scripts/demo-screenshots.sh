#!/usr/bin/env bash
# Capturas reales de ProyecThor para la web, sin tocar los datos del usuario.
#
#  - Perfil vacío temporal (HOME aparte) con contenido genérico de ejemplo.
#  - Compositor KWin virtual, aparte del escritorio.
#  - La app monta cada escena sola (PROYECTHOR_DEMO_SCENE) y guarda su imagen.
#
# Uso: scripts/demo-screenshots.sh [carpeta_salida]   (por defecto: web-shots/)
# Requiere: kwin_wayland, ffmpeg, magick y la app compilada en build-linux/.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/web-shots}"
BIN_DIR="$ROOT/build-linux"
read -ra SCENES <<< "${SCENES:-songs sections bible media services alerts locked shortcuts autosongs}"

[ -x "$BIN_DIR/ProyecThor" ] || { echo "Compila primero: cmake --build build-linux" >&2; exit 1; }
command -v kwin_wayland >/dev/null && command -v magick >/dev/null || { echo "Necesita kwin_wayland y magick" >&2; exit 1; }

DEMO_HOME="$(mktemp -d -t pthor-demo-XXXXXX)"
KWIN_PID=""
cleanup() {
    [ -n "$KWIN_PID" ] && kill "$KWIN_PID" 2>/dev/null || true
    sleep 1
    rm -rf "$DEMO_HOME"
}
trap cleanup EXIT

# ── Perfil de ejemplo ───────────────────────────────────────────────────────
DATA="$DEMO_HOME/.local/share/ProyecThor/assets"
mkdir -p "$DATA"/{songs,videos,images,backgrounds,bibles,overlays,services/templates} "$OUT"
# Perfil ya estrenado: sin asistente de bienvenida ni ventana de novedades
printf '{ "lastSeenVersion": "%s" }\n' "$(sed -n 's/^ *VERSION \([0-9.]*\)$/\1/p' "$ROOT/CMakeLists.txt" | head -1)" \
    > "$DEMO_HOME/.local/share/ProyecThor/settings_slint.json"

song() {  # song "Título" "Autor" "estrofa1" "estrofa2" ...
    local title="$1" author="$2"; shift 2
    { echo "Titulo: $title"; echo "Autor: $author"; echo
      for st in "$@"; do printf '%b\n\n' "$st"; done; } > "$DATA/songs/$title.txt"
}
song "Canción de ejemplo" "Autor de ejemplo" \
    "Esta es la primera estrofa\nde una canción de ejemplo\npara mostrar ProyecThor" \
    "Así se ve la letra en vivo\ncon el estilo de la pantalla\ntal como sale proyectada" \
    "Coro de ejemplo\nque se repite al final\ncon su propio color" \
    "Última estrofa de muestra\npara terminar la canción"
song "Nuevo amanecer" "Autor de ejemplo" \
    "Texto de ejemplo, primera línea\nsegunda línea de la estrofa" \
    "Estrofa de muestra número dos\ncon dos líneas de texto" \
    "Coro de ejemplo\nque se canta dos veces"
song "Luz en el camino" "Autor de ejemplo" \
    "Línea de ejemplo uno\nlínea de ejemplo dos" \
    "Otra estrofa de muestra\npara la demostración"
song "Canción de bienvenida" "Autor de ejemplo" \
    "Bienvenidos a la demostración\nde ProyecThor"


# Fondos e imágenes: arte propio de ProyecThor + degradados generados
for f in splash_bg1 splash_bg2 splash_bg5 splash_bg7; do
    [ -f "$ROOT/assets/$f.jpg" ] && cp "$ROOT/assets/$f.jpg" "$DATA/images/Fondo $f.jpg" && cp "$ROOT/assets/$f.jpg" "$DATA/backgrounds/"
done
if command -v magick >/dev/null; then
    magick -size 1920x1080 gradient:'#0f172a'-'#1e3a8a' "$DATA/backgrounds/Azul profundo.jpg"
    magick -size 1920x1080 gradient:'#3b0764'-'#be185d' "$DATA/images/Atardecer.jpg"
    magick -size 1920x1080 radial-gradient:'#f59e0b'-'#1c1917' "$DATA/images/Ámbar.jpg"
fi
if command -v ffmpeg >/dev/null; then
    ffmpeg -nostdin -v error -y -f lavfi -i "gradients=s=1280x720:d=6:speed=0.02:c0=0x0f172a:c1=0x2563eb:c2=0x7c3aed" \
        -c:v libx264 -pix_fmt yuv420p "$DATA/videos/Movimiento azul.mp4" || true
    ffmpeg -nostdin -v error -y -f lavfi -i "gradients=s=1280x720:d=6:speed=0.02:c0=0x431407:c1=0xf59e0b:c2=0xbe185d" \
        -c:v libx264 -pix_fmt yuv420p "$DATA/videos/Movimiento cálido.mp4" || true
fi

service() {  # service archivo nombre fecha plantilla(true|false)
    cat > "$DATA/services/$1.json" <<EOF
{ "format": "proyecthor-service", "version": 1, "name": "$2", "template": $4, "savedAt": "$3",
  "queue": [
    { "tab": 0, "title": "Canción de bienvenida", "kind": "CANCIÓN", "path": "$DATA/songs/Canción de bienvenida.txt" },
    { "tab": 0, "title": "Canción de ejemplo", "kind": "CANCIÓN", "path": "$DATA/songs/Canción de ejemplo.txt" },
    { "tab": 0, "title": "Nuevo amanecer", "kind": "CANCIÓN", "path": "$DATA/songs/Nuevo amanecer.txt" }
  ],
  "videoQueue": [ { "title": "Movimiento azul", "path": "$DATA/videos/Movimiento azul.mp4", "kind": "VIDEO", "isImage": false } ],
  "overlayQueue": [] }
EOF
}
service "Domingo 10_00" "Domingo 10:00" "06/12/2026 09:30" false
service "Reunión de jóvenes" "Reunión de jóvenes" "04/12/2026 19:00" false
mkdir -p "$DATA/services/templates"
( cd "$DATA/services" && sed 's/"template": false/"template": true/; s/"Domingo 10:00"/"Culto dominical"/' "Domingo 10_00.json" > "templates/Culto dominical.json" )
# Cola abierta al iniciar
cp "$DATA/services/Domingo 10_00.json" "$DATA/services/_actual.json"

# ── Compositor aislado ─────────────────────────────────────────────────────
# KWin virtual con su propio D-Bus: no aparece en pantalla, no toca el ratón ni
# el foco, y la app no ve los reproductores del usuario.
SOCKET="pthor-shots-$$"
env -u DISPLAY -u WAYLAND_DISPLAY HOME="$DEMO_HOME" dbus-run-session -- \
    kwin_wayland --virtual --width 1920 --height 1080 --socket "$SOCKET" \
    --no-lockscreen --no-global-shortcuts > "$DEMO_HOME/kwin.log" 2>&1 &
KWIN_PID=$!
for _ in $(seq 50); do [ -S "$XDG_RUNTIME_DIR/$SOCKET" ] && break; sleep 0.2; done
[ -S "$XDG_RUNTIME_DIR/$SOCKET" ] || { echo "KWin virtual no arrancó:" >&2; tail -5 "$DEMO_HOME/kwin.log" >&2; exit 1; }

for scene in "${SCENES[@]}"; do
    echo "· escena $scene"
    ( cd "$BIN_DIR" && env -u DISPLAY HOME="$DEMO_HOME" XDG_DATA_HOME="$DEMO_HOME/.local/share" \
        XDG_CONFIG_HOME="$DEMO_HOME/.config" WAYLAND_DISPLAY="$SOCKET" SLINT_BACKEND=winit-software \
        PROYECTHOR_DEMO_SCENE="$scene" PROYECTHOR_DEMO_SHOT="$DEMO_HOME/$scene.ppm" \
        timeout 40 dbus-run-session -- ./ProyecThor ) > "$DEMO_HOME/$scene.log" 2>&1 || true
    if [ -s "$DEMO_HOME/$scene.ppm" ]; then
        magick "$DEMO_HOME/$scene.ppm" "$OUT/$scene.png"
    else
        echo "  (sin imagen: escena omitida)" >&2; tail -5 "$DEMO_HOME/$scene.log" >&2
    fi
done

echo "Capturas en $OUT"
