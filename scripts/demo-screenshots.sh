#!/usr/bin/env bash
# Capturas reales de ProyecThor para la web, sin tocar los datos del usuario.
#
#  - Perfil vacío temporal (HOME aparte) con contenido genérico de ejemplo.
#  - Monitor virtual de Hyprland (headless) que no se ve en pantalla.
#  - La app monta cada escena sola (PROYECTHOR_DEMO_SCENE) y grim la captura.
#
# Uso: scripts/demo-screenshots.sh [carpeta_salida]   (por defecto: web-shots/)
# Requiere: Hyprland, grim, ffmpeg, magick y la app compilada en build-linux/.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/web-shots}"
BIN_DIR="$ROOT/build-linux"
MON="PTHOR-SHOTS"
WS="name:pthor-shots"
read -ra SCENES <<< "${SCENES:-songs sections bible media services alerts locked shortcuts}"
WAIT_SECS="${WAIT_SECS:-14}"

[ -x "$BIN_DIR/ProyecThor" ] || { echo "Compila primero: cmake --build build-linux" >&2; exit 1; }
command -v hyprctl >/dev/null && command -v grim >/dev/null || { echo "Necesita Hyprland y grim" >&2; exit 1; }

DEMO_HOME="$(mktemp -d -t pthor-demo-XXXXXX)"
PIDFILE="$DEMO_HOME/app.pid"
MON_CREATED=0

cleanup() {
    if [ -f "$PIDFILE" ]; then kill "$(cat "$PIDFILE")" 2>/dev/null || true; fi
    if [ "$MON_CREATED" = 1 ]; then
        sleep 1
        hyprctl output remove "$MON" >/dev/null 2>&1 || true
        hyprctl eval 'hl.window_rule({ name = "pthor-demo", enabled = false, match = { title = "^ProyecThor( .*)?$" } })' >/dev/null 2>&1 || true
    fi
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

cp "$ROOT/assets/bin/assets/bibles/SpanishRVR1960Bible.xml" "$DATA/bibles/" 2>/dev/null || true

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

# ── Monitor virtual (API Lua de Hyprland ≥ 0.55) ───────────────────────────
# El espacio "pthor-shots" es el predeterminado del monitor virtual y todas las
# ventanas de la demo van allí: nada aparece en las pantallas del usuario.
hyprctl eval 'hl.workspace_rule({ workspace = "'"$WS"'", monitor = "'"$MON"'", default = true, gaps_out = 0, gaps_in = 0, no_border = true, no_rounding = true })' >/dev/null
hyprctl eval 'hl.window_rule({ name = "pthor-demo", match = { title = "^ProyecThor( .*)?$" }, workspace = "'"$WS"' silent" })' >/dev/null
hyprctl output create headless "$MON" >/dev/null
MON_CREATED=1
sleep 1

# Geometría ("x,y wxh" para grim) de la ventana principal del proceso indicado.
demo_geometry() {
    hyprctl clients -j | python3 -c '
import json, sys
for c in json.load(sys.stdin):
    if c["pid"] == int(sys.argv[1]) and c["title"].startswith("ProyecThor —"):
        print("%d,%d %dx%d" % (c["at"][0], c["at"][1], c["size"][0], c["size"][1]))
        break' "$1"
}

for scene in "${SCENES[@]}"; do
    echo "· escena $scene"
    LAUNCH="$DEMO_HOME/launch.sh"
    {
        echo '#!/bin/sh'
        echo "echo \$\$ > '$PIDFILE'"
        echo "cd '$BIN_DIR'"
        # Renderizado por software: no depende del vsync del monitor virtual
        echo "exec env HOME='$DEMO_HOME' SLINT_BACKEND=winit-software PROYECTHOR_DEMO_SCENE=$scene ./ProyecThor"
    } > "$LAUNCH"
    chmod +x "$LAUNCH"
    hyprctl eval "hl.exec_cmd('$LAUNCH', { workspace = '$WS silent' })" >/dev/null
    sleep "$WAIT_SECS"
    GEO="$( [ -f "$PIDFILE" ] && demo_geometry "$(cat "$PIDFILE")" )"
    if [ -n "$GEO" ]; then
        grim -g "$GEO" "$OUT/$scene.png"   # solo la ventana: sin barras del escritorio
    else
        echo "  (sin ventana: escena omitida)" >&2
    fi
    kill "$(cat "$PIDFILE")" 2>/dev/null || true
    rm -f "$PIDFILE"
    sleep 2
done

echo "Capturas en $OUT"
