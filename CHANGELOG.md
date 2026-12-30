# Changelog

Todas las versiones de ProyecThor. Formato basado en [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/);
las notas de cada release de GitHub se generan a partir de la sección de su versión.

## [1.1.0] - 2026-12-27

### Novedades de la beta.2
- Detección «DetectionAuto»: reconoce por el sonido lo que suena en el reproductor, aunque el título no coincida. Usa primero tus canciones y busca en internet solo lo que falte. Si nada coincide, aparece en el panel derecho un buscador para escribir el nombre.
- DetectionAuto sigue la voz (también bandas en vivo): compara lo que se canta con tus canciones y marca la estrofa. El reconocimiento es opcional, se descarga con un botón (Windows y Linux, unos 70 MB) y todo se procesa en tu equipo.
- Modo Texto «Solo mis canciones», con «Buscar tempo» para ponerle tiempos a tu letra.
- CancionesAuto puede filtrar las letras por idioma: español o inglés.
- Experimental (Linux): CancionesAuto puede reconocer por micrófono la canción que suena con SongRec (Shazam).
- Contador en vivo de cuánto falta para la siguiente estrofa, y botón «Empezar canción» en modo Texto.
- CancionesAuto recuerda el Delay y la letra de cada canción: la segunda vez sale directa y sin internet.
- Seguir por sonido funciona aunque la canción se toque en otro tono.
- La app está traducida al inglés: interfaz, avisos, atajos y etiquetas.

### Biblia
- Pasajes en paralelo, pantalla completa y vista de libros en cuadrícula.
- Fondos de papel para la lectura y ajustes de letra.
- Lectura en voz alta (eSpeak NG, sin internet; se instala aparte).
- Ya no se incluyen Biblias con derechos de autor. El botón «?» explica cómo descargarlas en XML e importarlas.

### En Vivo y pantallas
- Un botón por pantalla para verla y encenderla. Solo aparecen Público y las prendidas; las demás se agregan con «+ Pantalla».
- Al proyectar letra, Biblia o fondo sin salidas prendidas se prende Público (con 2 monitores o más).
- La vista previa usa la misma composición que la salida real de Público y Stage.
- La página LAN muestra la referencia bíblica y usa la misma fuente, márgenes y cortes de línea que la vista previa. «Predeterminada» es ahora la sans del sistema en todas las pantallas.
- **CancionesAuto** (Más → Experimental, Linux): proyecta sola la letra de lo que suena en el reproductor; las canciones grabadas también se reconocen por el sonido. Panel de opciones: Delay para que la letra salga antes o después (1 s antes por defecto, recordado por canción) y búsqueda en tus propias canciones. Detección por reproductor, micrófono o texto (escribes la canción), con pausa y clic en una línea para ir a ella. Opción de quitar paréntesis y «//». Con «Elijo yo» se muestran las letras encontradas y eliges una. La coincidencia es por palabras clave: aguanta erratas y títulos de video distintos.
- Automático escucha el escritorio o el micrófono en las canciones con tiempos grabados.
- **Grabar tiempos**: pasa las estrofas una vez mientras suena la canción y quedan guardadas para Híbrido y Automático; sirve para canciones que no tienen tiempos en internet.
- Modo de letras **Manual / Automático / Híbrido**. El híbrido es para banda en vivo: tu primer cambio pone en marcha un reloj con los tiempos de la letra, «Empezar canción» arranca el reloj desde la introducción (útil si el audio suena fuera de la app), cada cambio manual lo vuelve a enganchar y ajusta el tempo, y se puede pausar. Requiere letra sincronizada.
- El paralelo de la Biblia acepta varias citas separadas por «;» y las proyecta juntas.
- En los fondos Papel y Sepia, el versículo bajo el ratón ya se puede leer.
- Con contenido fijo (letras, biblia, fondos de imagen), la página LAN y las salas en red muestran la misma imagen que Público, píxel a píxel. Con vídeo, reloj o aviso animado se siguen dibujando en el navegador.
- Fondos en lista o en cuadrícula, que se adapta al ancho del panel.
- Panel de Novedades más claro, por secciones y con etiquetas.
- El vídeo de fondo ahora llega a la página LAN.
- La vista previa de Stage usa los mismos colores que la pantalla real.
- Cada sala puede salir a un monitor propio o a la red local, con su dirección (/sala/número).
- «Sala 2 / Lobby» ya no reaparece después de borrarla.

## [1.0.0] - 2026-12-23

Primera versión estable de ProyecThor. Reúne todo lo probado durante las betas 1.0.0-beta a 1.0.0-beta.7.

### Interfaz
- Rediseño completo: isla de secciones superior con iconos sobre etiqueta, menú **Más**, barra de menús clásica y escalado automático de toda la interfaz en ventanas pequeñas (válida desde 1280x720).
- **Vista previa** siempre acoplada a la derecha: monitor, "Enviando señal a" (Todas, Público, LAN, Stage), controles en vivo (anterior/siguiente, Eliminar texto/fondo/overlay/todo, Congelar, Bloquear, Aviso), reproductor de música y **Pads** como rejilla de colores estilo MIDI. Sustituye a la antigua Barra En Vivo.
- Interruptores de salida Público, Stage y LAN y botón de escala en la cabecera de la Vista previa; selector de pantalla con las pantallas activas.
- **Capas activas** en la parte superior del panel Contenido, con estado vacío y acceso rápido para añadir capas.
- Paneles acoplables y redimensionables, con tres disposiciones predefinidas.
- Lista de estilos simplificada: un clic aplica el estilo a la pantalla inspeccionada; el editor permite elegir "Enviar estilo a" (todas o solo Público).
- Iconos SVG en lugar de glifos de texto, para que se vean igual en Windows, Linux y macOS.
- Asistente de bienvenida en el primer inicio y ventana de novedades.

### Cola de servicio
- Categorías por icono: Letras, Biblias, Documentos, Vídeos y Overlays, con reordenación por categoría y botón de quitar.
- **Playlists** con carpetas reales (guardar, abrir, mover y borrar) que sustituyen a "Cultos y plantillas".
- **Engranaje de la cola**: activa o desactiva el avance automático y elige el tiempo por imagen (5, 10, 15, 30 o 60 s). Se recuerda entre sesiones.

### Pantallas y salas
- Vista rediseñada solo para monitorear y crear salidas: tarjetas compactas con miniatura, estado y botón **Encender/Apagar** para Público, LAN y Stage.

### Overlays
- Editor de lienzo completo: arrastre fluido con guías de centrado, asas de redimensionado, propiedades por elemento, atajos de teclado y deshacer.
- Corregido: un overlay con solo una imagen mostraba el reloj.

### Rendimiento y estabilidad
- Menos memoria: se liberan las imágenes al quitar capas, las páginas de PDF se cargan en miniatura y la caché de imagen estática es más pequeña.
- Servidores móvil y remoto de Biblia más robustos: aviso si el puerto está ocupado y límite de intentos de PIN.
- Las actualizaciones exigen verificación SHA-256 antes de instalar.

### Canciones, Biblia y contenido
- Limpiador de letras al importar y editor de canciones con 1, 2, 3, 4 o auto líneas por diapositiva.
- **Editor de canciones por cuadros**: cada párrafo es una tarjeta numerada que se puede escribir, dividir, arrastrar para reordenar, borrar y recuperar. Vistas de texto corrido y de vista previa con el fondo y estilo que se proyectarán.
- Aviso cuando ya existe una canción con el mismo título.
- **Búsqueda de letras en internet** (lrclib.net) desde el editor y desde el buscador de Canciones (casilla «Mostrar resultados online»).
- **Avance automático** de diapositivas siguiendo la pista o el vídeo, con las letras sincronizadas.
- Nota flotante "Citas del sermón" que envía las citas a la cola.
- Navegador web embebido y documentos PDF (requiere poppler `pdftoppm`).

### Salidas y red
- Streaming LAN con URL y QR, control remoto y chat desde el móvil, envío a Smart TV (DLNA/UPnP) y envío OSC.

### Corregido
- Iconos cuadrados en Windows y otros glifos que no se mostraban.
- Novedades y notas de versión traducidas al idioma de la interfaz.

## [1.0.0-beta] - 2026-12-07

Primera beta pública del nuevo ProyecThor (C++17 + Slint + libmpv).

### Interfaz
- Nueva navegación: isla flotante de secciones arriba (Biblioteca, Canciones, Biblia, Multimedia, Música, Documentos) con panel **Más** en tres columnas: Diseño, Salidas y En vivo.
- Barra de menús clásica (Archivo, Editar, Ver, Proyección, Red, Herramientas, Ayuda).
- **Barra En Vivo** siempre visible abajo: anterior/siguiente, quitar texto/fondo/overlay, congelar, borrar todo y avisos.
- **Vista en vivo** desplegable desde la barra, o fija en la columna derecha.
- La Vista en vivo es una copia exacta a escala de la salida real: mismo tamaño de letra, saltos de línea, márgenes, efectos, avisos, proporción de pantalla y modo dividido.
- Cola de servicio bajo la biblioteca; el panel de contenido ocupa la columna alta.

### Funciones
- **Actualización automática**: al detectar una versión nueva se puede descargar (con barra de progreso y verificación SHA-256), instalar y reiniciar desde la propia app (instalador de Windows, AppImage y macOS).
- Arreglado el desplazamiento de los paneles de fondos y overlays.
- **Atajos de teclado configurables** (Ajustes › Atajos de teclado). Por defecto, F1–F5 en vivo, F6 quita los avisos y RePág/AvPág pasan diapositivas.
- **Avisos nativos** para Público y Stage, con animación, posición y color.
- **Bloquear salida** (F7): nada cambia lo proyectado hasta desbloquear (los avisos siguen funcionando). Se ve en la Vista en vivo y en la Barra En Vivo.
- **Cultos y plantillas**: guarda la cola de servicio con nombre (Ctrl+S), reábrela o úsala como plantilla. La cola se conserva al cerrar la app.
- Comprobación automática de actualizaciones al iniciar (incluye betas si usas una beta) y aviso «⬆ Actualización» en la barra superior.

### Rendimiento
- Miniaturas persistentes: se generan una sola vez (2.º fotograma en vídeos) al importar o en segundo plano, se guardan en los datos internos de la app y la interfaz nunca espera a ffmpeg.
- La pantalla de carga deja listas la biblioteca, las Biblias, los fondos, los overlays y las miniaturas, para que el primer cambio de sección no se congele. Su progreso es real (tarea por tarea y conteo de miniaturas), espera a todas las miniaturas nuevas y deja listo libmpv.
- Miniaturas de fondos en bucle: si el primer fotograma es oscuro (fundido de entrada) se elige otro más claro; también se precargan las carpetas de fondos añadidas por el usuario.
- Escaneo de multimedia más rápido con bibliotecas grandes.
- La Vista en vivo no procesa fotogramas cuando está oculta.

### Eliminado
- Sistema de plugins: sus funciones pasan a ser nativas (los avisos ya lo son; Canva, OBS, PowerPoint/Impress y YouTube vendrán como integraciones).
