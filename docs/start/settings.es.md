---
title: Ajustes
description: "Guía de cada sección de Ajustes: temas, pantalla y vídeo, rendimiento y GPU, bibliotecas, sistema, actualizaciones, idioma, atajos y barra superior."
order: 4
---

Abre **Ajustes** con el icono de la barra superior, con `Ctrl+,` o desde el menú Ver. La ventana tiene una barra lateral con nueve secciones agrupadas en cuatro bloques. Casi todos los cambios se aplican al instante y se guardan automáticamente.

| Grupo | Sección |
| --- | --- |
| Personalización | Apariencia y Temas · Secciones y barra superior |
| Proyección y hardware | Pantalla y Video · Rendimiento y GPU |
| Contenido y sistema | Biblioteca y Música · Sistema y Diagnóstico · Actualizaciones |
| Preferencias de usuario | Preferencias de Usuario (idioma) · Atajos de teclado |

## Apariencia y Temas

- **Temas**: hay 17 temas con vista previa en vivo al pasar el ratón: Adwaita oscuro, Adwaita claro, Naranja y Negro, Jazz, Ko-fi, Deadlock, Galaxia, Mek, Cyberpunk Neón, Emerald Studio, Crimson Velvet, Midnight Blue, Amethyst Violet, Titanium Silver, Navideño, DarkShift y AuroraShift. Dos son claros (Adwaita claro y Ko-fi); DarkShift y AuroraShift tienen fondo animado.
- **Filtro**: Todos, Oscuros o Claros.
- **Disposición de paneles**: Clásica, Contenido al medio o Espejo.
- **Efectos visuales**: transparencias Liquid Glass, degradado blanco y brillo superior, fondo ambiental degradado, luces ambientales con la música y animaciones de la interfaz. Desactívalos para ahorrar recursos en PCs modestas.

> **Nota:** Las etiquetas del filtro de temas («Todos (14)», «Oscuros (12)») no coinciden con el número real de temas de la lista (17); es un detalle de la interfaz actual.

## Secciones y barra superior

Interruptores para mostrar u ocultar cada sección en la isla superior: Biblioteca, Canciones, Biblia, Multimedia, Música, Documentos, Capturadora/cámara, Estilos/Shaders/Transiciones, Tiles, Centro de redes, Ayuda, Ko-fi, Matriz multi-pantalla y salas, Modo de escalado/FSR y Stage Display. El botón **Restaurar botones por defecto** vuelve a mostrarlo todo.

> **Atención:** Ajustes, la salida Público y los controles en vivo de la Vista previa (Quitar, Congelar, Borrar todo) están siempre visibles por seguridad y no se pueden ocultar.

## Pantalla y Video

- **Pantallas de envío de imagen**: lista de monitores detectados, con selección de cuál recibe **Público** y cuál **Stage Display**, botón **Detectar pantallas** y **Por defecto (Secundaria)**. Opciones de pantalla completa sin bordes para Público y para Stage (`Esc` para salir).
- **Resolución y frecuencia**: 720p, 1080p, 2160p 4K, 16:10 (1920×1200) o 4:3 (1440×1080); límite de FPS de 30, 60 o 120.
- **Interpolación fluida de movimiento (24/30 → 60 FPS)**: convierte fondos y vídeos de baja frecuencia en 60 FPS en tiempo real.
- **Ajuste de pantalla y encuadre**: *Recortar (Cover)*, *Estirar (Fill)* u *Original (Contain)*.
- **Super-resolución y nitidez**: algoritmo de reescalado *Off* (bilineal), *AMD FSR 1.0*, *FidelityFX CAS+* (marcado como recomendado), *NVIDIA NIS* o *LanczosHQ 4K*. Funcionan en cualquier gráfica, sin requerir Tensor Cores.

## Rendimiento y GPU

- **Hardware gráfico detectado** y botón **Liberar RAM**.
- **Aceleración por hardware (decodificación de vídeo)**: *Auto*, *NVIDIA* (CUDA/NVDEC), *Direct3D 11* (Windows), *VAAPI* (Linux) o *Solo CPU* (software).
- **Soporte NVIDIA NVENC / CUDA**, con respaldo automático en GPUs sin NVENC.
- **Modo Ultra-Ligero**: reduce la resolución interna de decodificación y limita la caché en RAM.
- **Renderizador por software**: dibuja la interfaz sin tarjeta gráfica, para equipos con drivers antiguos o con fallos. Se aplica al reiniciar la app.
- **Aplicar perfil recomendado para PC modesta**: 720p, 30 FPS, Modo Ultra-Ligero, reescalado Off y limpieza de buffers.
- **Purgar caché de miniaturas y buffers en RAM** sin detener la proyección.
- **Vista previa y prioridad de salida**: activar/desactivar la vista previa, limitar sus FPS (Auto, 15, 5 o 1) y **Priorizar salida de vídeo**. La salida al público siempre recibe el 100 % de los cuadros; estas opciones solo afectan a la vista previa del operador.

## Biblioteca y Música

Cuatro listas de **carpetas de escaneo** que se añaden a las carpetas internas: música, letras (canciones), multimedia y backgrounds. Cada lista permite elegir carpeta, pegar una ruta, añadir y quitar. Acciones rápidas: **Re-escanear todas las bibliotecas**, **Importar archivo a biblioteca** (canciones `.txt`/`.song`, vídeos, imágenes, PDFs o Biblias XML), **Importar fondo en bucle** (MP4/WebM o estáticos) e **Importar overlay PNG transparente**.

## Sistema y Diagnóstico

- Indicadores en tiempo real: **FPS**, **uso de CPU** y **memoria RAM** (con pico).
- **Ubicación de datos en este equipo** (rutas de AppData, canciones, Biblias, vídeos y documentos).
- **Herramientas del sistema**: Consola de diagnóstico y telemetría; Red local, Smart TV, Chat y Control celular (servidor LAN en el puerto 8080, QR móvil y firewall); Guía rápida, atajos y novedades.
- **Mostrar tutorial de bienvenida al abrir**.
- **Abrir ProyecThor Clásico (interfaz ImGui)**: lanza la interfaz heredada compartiendo los mismos archivos de datos.

## Actualizaciones

Muestra la versión instalada, el estado de la comprobación y el botón **Buscar actualizaciones en GitHub**. Más detalles en [Actualizaciones y novedades](updates). También incluye el botón de apoyo en Ko-fi.

## Preferencias de Usuario

Selector de **idioma de la interfaz**: *Español* o *English*. El cambio es inmediato; para añadir idiomas en el futuro solo hace falta un archivo de traducción nuevo (el repositorio guarda las traducciones en `translations/<idioma>/LC_MESSAGES/proyecthor.po`).

## Atajos de teclado

Lista todas las acciones agrupadas, cada una con su combinación actual. Para cambiarla: pulsa sobre la combinación, escribe la nueva (`Esc` cancela) y listo. Si la combinación ya la usa otra acción, esa pierde su atajo. Si un atajo se ha modificado, se muestra «por defecto: …». **Restaurar predeterminados** devuelve todos los atajos a su valor original. Los atajos funcionan en toda la aplicación salvo mientras escribes en un campo de texto. La tabla completa está en la [referencia de atajos](keyboard-shortcuts).
