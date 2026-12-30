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
            3, "1.1.0",
            "VERSIÓN 1.1.0 - LETRAS AUTOMÁTICAS, BIBLIA Y PANTALLAS", "NUEVA",
            "splash_bg2.jpg",
            "> Letras que avanzan solas, Biblia renovada y control de cada pantalla.\n"
            "### CancionesAuto · experimental (Linux)\n"
            "• [NUEVO] Proyecta sola la letra de lo que suena. Está en Más > Experimental.\n"
            "• [NUEVO] Detecta por el reproductor, por micrófono o escribiendo el nombre de la canción.\n"
            "• [NUEVO] Puedes elegir entre las letras encontradas y volver a elegir si te equivocas.\n"
            "• [NUEVO] Delay para adelantar o atrasar, pausa y clic en una línea para ir a ella.\n"
            "• [NUEVO] Opción de quitar lo que va entre paréntesis y las marcas «//».\n"
            "• [NUEVO] Recuerda el Delay y la letra de cada canción, también sin internet.\n"
            "• [MEJORA] Sigue por sonido aunque la canción se toque en otro tono.\n"
            "### Canciones y letras\n"
            "• [NUEVO] Grabar tiempos: pasa las estrofas una vez y la próxima avanzan solas.\n"
            "• [NUEVO] Modo híbrido para banda en vivo: avanza con los tiempos y tú lo corriges.\n"
            "• [NUEVO] Automático escucha el audio en las canciones con tiempos grabados (Linux).\n"
            "### Biblia\n"
            "• [NUEVO] Pasajes en paralelo, con varias citas separadas por «;».\n"
            "• [NUEVO] Pantalla completa, libros en cuadrícula, fondos de papel y ajustes de letra.\n"
            "• [NUEVO] Lectura en voz alta sin internet (eSpeak NG, se instala aparte).\n"
            "• [CAMBIO] Ya no se incluyen Biblias con derechos de autor. El botón «?» explica cómo importarlas.\n"
            "### En Vivo y pantallas\n"
            "• [MEJORA] Un botón por pantalla; las demás se agregan con «+ Pantalla».\n"
            "• [NUEVO] Al proyectar sin salidas prendidas se prende Público (con 2 monitores o más).\n"
            "• [MEJORA] La vista previa usa la misma composición que la salida real.\n"
            "• [NUEVO] Cada sala sale a un monitor propio o a la red local (/sala/número).\n"
            "### Red local y otros\n"
            "• [NUEVO] Con contenido fijo, LAN y salas en red muestran la misma imagen que Público.\n"
            "• [CORREGIDO] El vídeo de fondo llega a LAN, con la referencia bíblica y la misma fuente.\n"
            "• [CORREGIDO] «Sala 2 / Lobby» ya no reaparece después de borrarla.\n"
            "• [NUEVO] Fondos en lista o cuadrícula y un panel de Novedades más claro.",
            false,
            "VERSION 1.1.0 - AUTOMATIC LYRICS, BIBLE AND SCREENS",
            "> Lyrics that advance on their own, a renewed Bible and control over every screen.\n"
            "### CancionesAuto · experimental (Linux)\n"
            "• [NEW] Projects the lyrics of whatever is playing. Find it in More > Experimental.\n"
            "• [NEW] Detects from the player, the microphone or by typing the song name.\n"
            "• [NEW] Pick among the lyrics found, and pick again if you get it wrong.\n"
            "• [NEW] Delay to move lyrics earlier or later, pause, and click a line to jump to it.\n"
            "• [NEW] Option to remove text in parentheses and \"//\" marks.\n"
            "• [NEW] Remembers each song's delay and lyrics, even offline.\n"
            "• [IMPROVED] Sound following works even when the song is played in another key.\n"
            "### Songs and lyrics\n"
            "• [NEW] Record timings: step through the stanzas once and next time they advance alone.\n"
            "• [NEW] Hybrid mode for live bands: it follows the timings and you correct it.\n"
            "• [NEW] Automatic listens to the audio for songs with recorded timings (Linux).\n"
            "### Bible\n"
            "• [NEW] Parallel passages, with several references separated by \";\".\n"
            "• [NEW] Full screen, grid book view, paper backgrounds and font settings.\n"
            "• [NEW] Offline read aloud (eSpeak NG, installed separately).\n"
            "• [CHANGED] Copyrighted Bibles are no longer included. The \"?\" button explains how to import them.\n"
            "### Live and screens\n"
            "• [IMPROVED] One button per screen; add others with \"+ Screen\".\n"
            "• [NEW] Projecting with no output on turns on Audience (with 2 or more monitors).\n"
            "• [IMPROVED] The preview uses the same composition as the real output.\n"
            "• [NEW] Each room can go to its own monitor or the local network (/sala/number).\n"
            "### Local network and more\n"
            "• [NEW] With still content, LAN and network rooms show the same image as Audience.\n"
            "• [FIXED] Video backgrounds reach LAN, with the Bible reference and the same font.\n"
            "• [FIXED] \"Sala 2 / Lobby\" no longer comes back after you delete it.\n"
            "• [NEW] Backgrounds as list or grid, and a clearer What's New panel.",
        },
        {
            2, "1.0.0",
            "VERSIÓN 1.0.0 - PRIMERA VERSIÓN ESTABLE", "ESTABLE",
            "splash_bg5.jpg",
            "### Interfaz\n"
            "• [NUEVO] Vista previa siempre a la derecha con controles en vivo (anterior/siguiente, Eliminar, Congelar, Bloquear, Aviso), reproductor de música y Pads de colores estilo MIDI. Sustituye a la Barra En Vivo.\n"
            "• [NUEVO] Isla de secciones con iconos sobre etiqueta y escalado automático de toda la interfaz en ventanas pequeñas.\n"
            "• [NUEVO] Interruptores Público, Stage y LAN y botón de escala en la cabecera de la Vista previa.\n"
            "• [MEJORA] Capas activas arriba del panel Contenido. Paneles acoplables y redimensionables.\n"
            "\n"
            "### Pantallas y salas\n"
            "• [NUEVO] Vista rediseñada solo para monitorear y crear salidas: tarjetas compactas con miniatura, estado y botón Encender/Apagar para Público, LAN y Stage.\n"
            "\n"
            "### Canciones\n"
            "• [NUEVO] Editor por cuadros numerados: escribe, divide, arrastra para reordenar y recupera tarjetas borradas. Vista de texto y vista previa con tu fondo y estilo.\n"
            "• [NUEVO] Búsqueda de letras en internet (lrclib.net) desde el editor y desde el buscador de Canciones.\n"
            "• [NUEVO] Avance automático de diapositivas siguiendo la pista o el vídeo, con letras sincronizadas.\n"
            "• [NUEVO] Aviso si ya existe una canción con el mismo título.\n"
            "\n"
            "### Cola de servicio\n"
            "• [NUEVO] Categorías con iconos (Letras, Biblias, Documentos, Vídeos, Overlays), reordenar dentro de cada categoría y playlists con carpetas.\n"
            "• [NUEVO] Engranaje de la cola: activa o desactiva el avance automático y elige el tiempo por imagen (5, 10, 15, 30 o 60 s).\n"
            "\n"
            "### Overlays\n"
            "• [NUEVO] Editor de lienzo completo: arrastre fluido con guías de centrado, asas de redimensionado, propiedades por elemento, atajos de teclado y deshacer.\n"
            "• [CORREGIDO] Un overlay con solo una imagen ya no muestra el reloj.\n"
            "\n"
            "### Rendimiento y estabilidad\n"
            "• [MEJORA] Menos memoria: se liberan las imágenes al quitar capas, las páginas de PDF se cargan en miniatura y la caché de imagen estática es más pequeña.\n"
            "• [MEJORA] Servidores móvil y remoto de Biblia más robustos: aviso si el puerto está ocupado y límite de intentos de PIN.\n"
            "• [MEJORA] Las actualizaciones exigen verificación SHA-256 antes de instalar.",
            false,
            "VERSION 1.0.0 - FIRST STABLE RELEASE",
            "### Interface\n"
            "• [NEW] Preview always on the right with live controls (previous/next, Clear, Freeze, Lock, Alert), music player and MIDI-style color Pads. Replaces the Live Bar.\n"
            "• [NEW] Section island with icons over labels and automatic UI scaling on small windows.\n"
            "• [NEW] Audience, Stage and LAN switches and the scale button in the Preview header.\n"
            "• [IMPROVED] Active layers above the Content panel. Dockable, resizable panels.\n"
            "\n"
            "### Screens and rooms\n"
            "• [NEW] Redesigned view only for monitoring and creating outputs: compact cards with thumbnail, status and a Turn on/Turn off button for Audience, LAN and Stage.\n"
            "\n"
            "### Songs\n"
            "• [NEW] Numbered card editor: type, split, drag to reorder and recover deleted cards. Plain text view and preview with your background and style.\n"
            "• [NEW] Online lyrics search (lrclib.net) from the editor and from the Songs search box.\n"
            "• [NEW] Automatic slide advance that follows the track or video, using synced lyrics.\n"
            "• [NEW] Warning when a song with the same title already exists.\n"
            "\n"
            "### Service queue\n"
            "• [NEW] Icon categories (Lyrics, Bibles, Documents, Videos, Overlays), reorder within each category and playlists with folders.\n"
            "• [NEW] Queue gear: turn auto-advance on or off and choose the time per image (5, 10, 15, 30 or 60 s).\n"
            "\n"
            "### Overlays\n"
            "• [NEW] Full canvas editor: smooth dragging with center guides, resize handles, per-element properties, keyboard shortcuts and undo.\n"
            "• [FIXED] An overlay with only an image no longer shows the clock.\n"
            "\n"
            "### Performance and stability\n"
            "• [IMPROVED] Less memory: images are released when layers are removed, PDF pages load as thumbnails and the static image cache is smaller.\n"
            "• [IMPROVED] More robust mobile and Bible remote servers: a warning when the port is busy and a PIN attempt limit.\n"
            "• [IMPROVED] Updates require SHA-256 verification before installing.",
        },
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
