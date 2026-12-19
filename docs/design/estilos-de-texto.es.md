---
title: Estilos de texto
description: Crea, guarda y asigna estilos de letra (fuente, color, efectos, posición) a Público, LAN, Stage o a cada sala.
order: 3
---

## Qué es

Un **estilo de texto** guarda cómo se ve la letra proyectada: fuente, tamaño, color, efectos, alineación y la caja donde se coloca. Los estilos se guardan como archivos `.theme` en la carpeta `themes` de los datos de la aplicación (y también en la configuración). Puedes tener varios y asignar uno distinto a cada pantalla.

Acceso: **Más › Diseño › Estilos de texto**, el atajo **Ctrl+7**, o **Editar › Nuevo estilo de texto…**.

## Elegir a qué pantalla se envía

En la galería, la barra **Enviar estilo a:** indica el destino (se muestra a su lado):

- **Todas**: aplica a todas las pantallas.
- **Público**, **LAN**, **Stage** y cada sala extra: solo a esa pantalla.

Reglas reales del código:

- Aplicar a **Público** no toca las demás.
- Aplicar a **LAN, Stage o una sala** activa automáticamente su **estilo propio**, sin afectar a Público.
- En la página de Pantallas cada salida muestra «Estilo propio: …» o «Siguiendo estilo de Público (…)»; el botón **Activar estilo propio** lo alterna. Al desactivarlo, la pantalla vuelve a copiar el estilo de Público.
- En Red › LAN existe el interruptor «Usar estilo de letra independiente en LAN» (ideal para letras gigantes en LAN).

## Galería de estilos

Cada tarjeta muestra una muestra «Aa Bb Cc», el resumen (tamaño, fuente, Sombra, Contorno, Glow, Neón, 3D, Caja, +Índice) y las pantallas donde está en uso. Botones:

- **Aplicar a …** / **Aplicado**: lo aplica al destino elegido.
- **Editar**, **+** (duplicar, añade «(Copia)») y la papelera.
- Fila **Enviar a:** con botones Todas / Público / LAN / Stage para asignarlo con un clic.

## Crear o editar un estilo

1. Pulsa **Crear Nuevo Estilo** (o **Editar** en una tarjeta). El nuevo parte del estilo de la pantalla destino y propone el nombre «Mi Estilo N».
2. Escribe el nombre arriba (ej. «Alabanza Principal», «LAN Gigante»).
3. A la izquierda tienes un lienzo 16:9 con tu fondo actual. **Arrastra la caja** para moverla o su **esquina inferior derecha** para cambiar el área; el tamaño de la fuente no cambia.
4. Elige **Caja: Letras** o **Caja: Índice (Solo Biblia)** y ajusta Posición X/Y, Ancho y Alto con los deslizadores.
5. A la derecha, el inspector:
   - Fuente (selector de fuentes del sistema o presets Default / Sans / Serif / Mono), peso Normal / Negrita / Extra y **tamaño 20–220 px**.
   - Alineación horizontal (Izq / Centro / Der) y vertical (Arriba / Medio / Abajo).
   - Color con paleta rápida y deslizadores R, G, B.
   - Efectos: Sombra, Contorno, Resplandor, Neón, Texto 3D, Subrayado, MAYÚSCULAS y Caja oscura detrás.
   - **Ajuste automático** si el texto no cabe: **Normal**, **Auto-Achicar** (reduce la fuente) o **Auto-Cortar** (divide en diapositivas consecutivas).
6. Pulsa **Guardar y Aplicar**. **Cancelar** restaura el estilo anterior.

### Índice de Biblia

La caja **Índice** (la cita, p. ej. «Salmos 145:3») tiene su propio estilo independiente: interruptor «Mostrar Índice en Versículos de Biblia», fuente, tamaño 14–72 px, colores Blanco/Dorado/Celeste/Plata o RGB y efectos propios. Las canciones no muestran índice.

> **Tip:** crea un estilo «LAN Gigante» con letra grande y asígnalo solo a LAN para que el proyector principal conserve su tamaño.

> **Nota:** si editas un estilo que ya usan otras pantallas, esas pantallas se actualizan al guardar.

> **Atención:** dos estilos con el mismo nombre comparten archivo `.theme`; al guardar con un nombre existente se sobrescribe. Si renombras un estilo, el archivo antiguo se borra.
