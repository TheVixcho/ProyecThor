# Changelog

Todas las versiones de ProyecThor. Formato basado en [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/);
las notas de cada release de GitHub se generan a partir de la sección de su versión.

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
