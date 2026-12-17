#pragma once
#include <vector>
#include <string>

namespace ProyecThor::UI {

struct UpdateVersionInfo {
    int         id;
    const char* version;
    const char* modalBadge;
    const char* cardBadge;
    const char* coverFile;
    const char* summary;
    bool        isBeta = false;
    // Versión en inglés (si está vacía se muestra la española).
    const char* modalBadgeEn = "";
    const char* summaryEn    = "";
};

// Notas de versión que se muestran dentro de la app (Ayuda › Novedades).
// La más reciente va primero. Mantener en sintonía con CHANGELOG.md.
inline const std::vector<UpdateVersionInfo>& GetPatchNotesRegistry() {
    static const std::vector<UpdateVersionInfo> s_Registry = {
        {
            1, "1.0.0-beta",
            "VERSIÓN 1.0.0 BETA - NUEVA INTERFAZ, VISTA EN VIVO EXACTA Y CULTOS GUARDADOS", "BETA PÚBLICA",
            "splash_bg7.jpg",
            "### Interfaz\n"
            "• [NUEVO] Isla de secciones arriba (Biblioteca, Canciones, Biblia, Multimedia, Música, Documentos) con panel «Más»: Diseño, Salidas y En vivo.\n"
            "• [NUEVO] Barra de menús clásica: Archivo, Editar, Ver, Proyección, Red, Herramientas y Ayuda.\n"
            "• [NUEVO] Barra En Vivo siempre visible y Vista en vivo desplegable o fija en la columna derecha.\n"
            "• [MEJORA] La Vista en vivo es una copia exacta a escala de la pantalla proyectada: mismo tamaño de letra, saltos de línea, márgenes, efectos, avisos y proporción.\n"
            "\n"
            "### En vivo\n"
            "• [NUEVO] Bloquear salida (F7): nada cambia lo proyectado hasta desbloquear; los avisos siguen funcionando.\n"
            "• [NUEVO] Avisos nativos para Público y Stage con animación, posición y color.\n"
            "• [NUEVO] Atajos de teclado configurables (F1–F7 en vivo, RePág/AvPág para pasar diapositivas).\n"
            "\n"
            "### Cultos\n"
            "• [NUEVO] Guarda la cola de servicio con nombre (Ctrl+S), reábrela o úsala como plantilla. La cola se conserva al cerrar la app.\n"
            "\n"
            "### Rendimiento\n"
            "• [MEJORA] Miniaturas guardadas en los datos de la app (2.º fotograma en vídeos): se generan una sola vez y la interfaz nunca espera.\n"
            "• [MEJORA] La pantalla de carga deja listas biblioteca, Biblias, fondos y miniaturas: cambiar de sección ya no se congela.\n"
            "• [MEJORA] Comprobación automática de actualizaciones al iniciar (incluye betas).\n"
            "\n"
            "### Eliminado\n"
            "• Sistema de plugins: sus funciones pasan a ser nativas.",
            true,
            "VERSION 1.0.0 BETA - NEW INTERFACE, EXACT LIVE VIEW AND SAVED SERVICES",
            "### Interface\n"
            "• [NEW] Section island at the top (Library, Songs, Bible, Media, Music, Documents) with a “More” panel: Design, Outputs and Live.\n"
            "• [NEW] Classic menu bar: File, Edit, View, Projection, Network, Tools and Help.\n"
            "• [NEW] Always-visible Live Bar, and a Live view that unfolds or pins to the right column.\n"
            "• [IMPROVED] The Live view is an exact scaled copy of the projected screen: same font size, line breaks, margins, effects, alerts and aspect ratio.\n"
            "\n"
            "### Live\n"
            "• [NEW] Lock output (F7): nothing changes what is projected until you unlock; alerts keep working.\n"
            "• [NEW] Native alerts for Audience and Stage with animation, position and color.\n"
            "• [NEW] Configurable keyboard shortcuts (F1–F7 live, PgUp/PgDn to move slides).\n"
            "\n"
            "### Services\n"
            "• [NEW] Save the service queue by name (Ctrl+S), reopen it or use it as a template. The queue is kept when you close the app.\n"
            "\n"
            "### Performance\n"
            "• [IMPROVED] Thumbnails stored in the app data (2nd frame for videos): generated only once and the interface never waits.\n"
            "• [IMPROVED] The loading screen leaves the library, Bibles, backgrounds and thumbnails ready: switching section no longer freezes.\n"
            "• [IMPROVED] Automatic update check on startup (includes betas).\n"
            "\n"
            "### Removed\n"
            "• Plugin system: its features are now native."
        },
    };
    return s_Registry;
}

} // namespace ProyecThor::UI
