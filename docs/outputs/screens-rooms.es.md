---
title: Pantallas y salas
description: La matriz multipantalla: controla por separado Público, LAN, Stage y salas extra con sus capas y estilos.
order: 3
---

## Qué es

**Pantallas y salas** (menú «Más» > columna Salidas, título «Salidas › Pantallas y salas») es la matriz multipantalla. Cada salida es una «pantalla» con su propio contenido, capas y, opcionalmente, su propio estilo de letra. Se abre también con el botón de capas de la cabecera de la Vista previa. Si no la ves, actívala en Ajustes > Barra superior (**Matriz Multi-Pantalla y Salas**).

Pantallas que existen por defecto:

| Pantalla | Insignia | Salida real |
|---|---|---|
| Público Principal | HDMI / VENTANA | Ventana Público |
| LAN / Smart TV (8080) | RED WI-FI / LAN | Servidor de transmisión LAN |
| Stage / Escenario | MONITOR ESCENARIO | Ventana Stage Display |
| Sala 2 / Lobby | SALA INDEPENDIENTE | Sala extra (virtual) |

## Cómo usarla

### Destino de la señal

En la parte superior, **DESTINO:** tiene los botones **Todas**, **Público**, **LAN** y **Stage** (los mismos que «Enviando señal a» de la Vista previa). Cada tarjeta de pantalla tiene además:

- **Enviar Solo Aquí / Destino Activo:** envía lo que proyectes solo a esa pantalla.
- **Ver en Monitor / En Monitor:** la muestra en la Vista previa.
- **Pantalla 1, 2…:** (Público y Stage, si hay más de un monitor físico) elige el monitor.

### Crear y borrar salas

1. Escribe un nombre en «Nueva sala (ej. Sala Niños)…» y pulsa Intro, o pulsa **Nueva Sala**. Si lo dejas vacío se llama «Sala N».
2. La sala nueva se selecciona como destino y como pantalla inspeccionada, y copia el estilo de texto de Público.
3. Las salas extra tienen un icono de papelera para eliminarlas. Las tres primeras pantallas no se pueden borrar.

### Capas activas y acciones por pantalla

Cada tarjeta muestra una minivista 16:9 y **CAPAS ACTIVAS** con botones que activan o quitan (el «×») cada capa: **Tiempo / Reloj**, **Letras**, **Fondo** y **Aviso**. Debajo:

- **Enviar Selección:** manda a esa pantalla lo que tengas seleccionado.
- **Clonar Público:** copia el estado de Público (no está en la tarjeta de Público).
- **Limpiar:** vacía esa pantalla.

### Estilo propio por pantalla

Cada tarjeta incluye un bloque de estilo: pulsa **Activar estilo propio** para que esa pantalla use un estilo de letra guardado distinto al de Público (por ejemplo, letras más grandes en Stage o LAN) sin afectar a las demás. Si no tienes estilos guardados, el botón **Crear Estilo** te lleva a Diseño > Estilos.

## Limitaciones

> **Nota:** en el código revisado solo Público (ventana), LAN (servidor) y Stage (ventana) tienen salida física. Las salas extra mantienen su estado, capas, estilo y vista previa dentro de la aplicación, pero no se encontró una ventana ni una transmisión propia asociada a ellas. Su uso práctico actual es como destinos de preparación y vista previa.

- Las pantallas LAN, Stage y las salas aparecen como botones de destino en la Vista previa solo mientras estén activas (una sala se considera activa si tiene texto, fondo, overlay o aviso).
- Las salas y los estilos asignados se guardan con la sesión.

## Solución de problemas

- **Envié algo y no sale en una pantalla:** revisa el destino («Todas» o una sola) y que esa salida esté abierta (Público, Stage o LAN).
- **No veo los botones «Pantalla 1/2»:** solo aparecen si se detecta más de un monitor.
