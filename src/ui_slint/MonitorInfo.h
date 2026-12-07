#pragma once

#include <string>
#include <vector>

namespace ProyecThor::SlintUI {

// Geometría e identidad de un monitor físico en coordenadas globales del escritorio.
// x/y es la esquina superior izquierda del monitor dentro del espacio virtual
// (p. ej. el monitor secundario a la derecha del principal tendría x = ancho
// del principal). Se usa para posicionar las ventanas de proyección (Público y
// Stage Display) sobre el monitor correcto antes de ponerlas en pantalla completa.
struct MonitorInfo {
    int         x = 0;
    int         y = 0;
    int         width = 0;
    int         height = 0;
    bool        isPrimary = false;
    std::string name;         // Identificador estable del conector/dispositivo (ej. "HDMI-A-2", "DP-9", "\\\\.\\DISPLAY2")
    std::string friendlyName; // Modelo o nombre legible si el SO lo expone (ej. "VG27AQ1A", "SAMSUNG")
    int         workspaceId = -1; // Wayland/Hyprland: activeWorkspace.id
};

// Enumera los monitores conectados y activos. Devuelve una lista vacía si no se
// puede detectar (p. ej. Wayland genérico sin XWayland); en ese caso la
// proyección usa el comportamiento por defecto del compositor.
//
// El orden es estable: el monitor primario primero (índice 0) cuando se puede
// determinar, seguido por las pantallas secundarias ordenadas por posición.
std::vector<MonitorInfo> EnumerateMonitors();

// Índice del monitor recomendado por defecto para la salida Público:
// prioriza siempre la pantalla secundaria del usuario (primera no principal si
// hay 2+ pantallas, o índice 1 si ninguna reporta flag primario).
// Devuelve 0 si solo hay 1 pantalla o no hay información.
int DefaultProjectionMonitorIndex(const std::vector<MonitorInfo>& monitors);

// Índice del monitor recomendado por defecto para Stage Display / Escenario:
// si hay 3+ monitores, prioriza un monitor libre distinto del principal y del
// asignado a Público; con 2 monitores elige uno distinto al de Público para no
// tapar la proyección en vivo. Devuelve 0 si solo hay 1 pantalla.
int DefaultStageMonitorIndex(const std::vector<MonitorInfo>& monitors, int audienceMonitorIdx);

// Etiqueta compacta legible con conector/modelo y resolución
// (p. ej. "DP-9 (VG27AQ1A) • 2560×1440").
std::string FormatMonitorDetail(const MonitorInfo& m);

// true si la colocación debe confirmarse con MoveWindowToMonitorNative antes de
// pedir pantalla completa (Hyprland: set_position() se ignora; Windows: hace falta
// el HWND real para mover la ventana con coordenadas físicas actualizadas).
bool PlacementNeedsNativeMove();

// Mueve la ventana de este proceso con el título indicado al monitor destino usando
// la API nativa (Hyprland IPC o Win32), sin robar el foco del operador.
// `offset` desplaza la esquina superior izquierda (modo ventana).
// Devuelve true solo si la ventana existe y quedó en ese monitor; false si no aplica
// en esta plataforma o la ventana aún no fue mapeada.
bool MoveWindowToMonitorNative(const std::string& windowTitle,
                               const MonitorInfo& targetMonitor,
                               int offset);

} // namespace ProyecThor::SlintUI
