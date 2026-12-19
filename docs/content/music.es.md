---
title: Música y estudio de audio
description: Reproductor de música de fondo con carátulas, aleatorio, ecualizador de 5 bandas, EQ dinámica y efectos de sala.
order: 7
---

## Qué es

**Música** (`Ctrl+5`) es el reproductor de audio para música de ambiente antes, durante y después del culto. Es independiente de la imagen que se proyecta: reproducir una pista **no cambia** lo que ve el público.

Formatos: `.mp3`, `.wav`, `.flac`, `.ogg`, `.m4a`, `.opus`. Las pistas se buscan (recursivamente) en las carpetas `audio` y `music` de los datos de la app y en las carpetas de música extra que añadas en **Ajustes** (ver [Biblioteca](library-hub)).

## Usar la biblioteca de música

1. Abre **Música** (`Ctrl+5`). Si está vacía, usa **Importar Audio** o **Añadir carpeta**.
2. Las pistas aparecen en una cuadrícula con la carátula incrustada en el archivo (si la tiene). Escribe en **Buscar música...** para filtrar.
3. Haz clic en una pista para reproducirla. **Aleatorio** activa el modo aleatorio; nunca repite la pista actual.
4. Al pasar el ratón por una pista aparecen acciones: añadir a la **cola**, **renombrar** y **eliminar**.

Atajos en esta pantalla: `←`/`→` pista anterior/siguiente de la cuadrícula, `↑`/`↓` fila arriba/abajo, `Intro` reproduce la pista marcada y `Espacio` pausa o reanuda.

## Controles de reproducción

Mientras suena música, bajo el **Preview** aparece un bloque con la carátula, el título, el tiempo y una barra de posición para saltar. Los botones son: **anterior**, **reproducir/pausar**, **detener**, **siguiente**, **repetir** y el icono de deslizadores, que abre el **estudio de audio**.

## Estudio de audio

El estudio es un panel flotante con la forma de onda de la pista (haz clic o arrastra sobre ella para saltar), el volumen y dos pestañas.

### Ecualizador

- **Presets**: Plano, Alabanza, Voz, Acústico, Bajos y Estudio. Elegir uno activa el ecualizador.
- **EQ 5 Bandas: ON/OFF**: activa o desactiva las cinco bandas (60 Hz Sub/Graves, 230 Hz Cuerpo, 910 Hz Medios/Voz, 3,6 kHz Presencia, 12 kHz Brillo/Aire). Mover una banda enciende el EQ y pasa a ajuste manual. Cada banda admite hasta ±12 dB.
- **EQ Dinámica**: analiza el audio en tiempo real y corrige cada banda automáticamente para nivelar el balance. La **Intensidad** puede ser **Suave**, **Media** o **Fuerte**. Una línea de estado indica qué hace.

### Efectos

- Tamaño de sala: **Sala**, **Capilla** o **Catedral** (cambia la profundidad de la reverberación).
- Deslizadores **Reverb**, **Eco** y **Ensanchado** (de 0 a 100).
- **Quitar** pone los tres a cero.

> **Nota:** La reverb está simulada con ecos tempranos y los efectos se aplican **solo a la música**, no al sonido de los vídeos.

## Música en la cola y en Biblioteca

- Una pista puede añadirse a la **cola de servicio**; aparece en la pestaña de **Letras** (icono de nota) con icono de auriculares. Al hacer clic se reproduce.
- En el hub de **Biblioteca**, las pistas muestran **Reproducir** en vez de **Proyectar**.
- En **Ajustes** existe la opción **Luces ambientales con la música**, que hace latir las luces del fondo de la aplicación al ritmo de graves, medios y agudos.

> **Tip:** Para una reunión de predicación, prueba el preset **Voz** (recorta graves y realza medios) y para alabanza el preset **Alabanza**.

## Limitaciones

- No hay listas de reproducción de música propias: usa la cola de servicio para ordenar pistas.
- Las pistas se ordenan por nombre; en Música no hay orden por fecha como en Canciones o Multimedia.
