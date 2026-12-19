---
title: Referencia de atajos de teclado
description: "Tabla completa de las acciones con atajo de ProyecThor, sus teclas por defecto y cómo reasignarlas."
order: 5
---

ProyecThor trae **60 acciones** con atajo de teclado configurable. Esta página lista todas, agrupadas como en Ajustes › Atajos de teclado, con su combinación por defecto. Las acciones sin combinación («sin asignar») existen y puedes asignarles la tecla que quieras.

## Cómo funcionan

- Los atajos funcionan en **toda la aplicación**, salvo mientras escribes en un campo de texto.
- Se leen como combinaciones de `Ctrl`, `Alt` y `Shift` más una tecla: letras, números, signos, flechas, `F1`–`F24`, `Inicio`, `Fin`, `RePág`, `AvPág`, `Insert`, `Supr`, `Intro`, `Esc`, `Espacio`, `Tab` y `Retroceso`. También se admiten caracteres no ASCII como la `ñ`.
- Las teclas modificadoras solas (Shift, Ctrl, Alt…) no se pueden asignar.
- Los menús muestran a su derecha el atajo de cada acción.
- En **macOS** `Ctrl` se muestra como `⌘`.

> **Nota:** Los nombres de las acciones de esta tabla son los de la lista de Atajos de teclado. En los menús algunos textos varían ligeramente; por ejemplo, la acción «Cultos y plantillas» aparece en el menú Archivo como «Playlists…» en versiones recientes.

## Cambiar un atajo

1. Abre **Ajustes › Atajos de teclado** (o **Herramientas › Atajos de teclado…**).
2. Pulsa sobre la combinación de la acción que quieres cambiar. Aparece «Pulsa una tecla…».
3. Pulsa la nueva combinación. Con `Esc` cancelas.
4. Para dejar una acción sin atajo, usa el botón de borrar de su fila.
5. **Restaurar predeterminados** devuelve todo a los valores de fábrica.

> **Atención:** Si eliges una combinación que ya usa otra acción, **se le quita a esa acción** (queda sin asignar). Fíjate en el aviso de estado de la ventana.

Las modificaciones se guardan en `settings_slint.json` (clave `shortcuts`): solo se guardan las acciones cuyo atajo difiere del predeterminado. Una acción modificada muestra «por defecto: …» junto a su combinación.

> **Tip:** Para una operación en vivo rápida, los atajos clave son `F1` (quitar texto), `F2` (quitar fondo), `F3` (quitar overlay), `F4` (congelar), `F5` (borrar todo), `F6` (quitar avisos), `F7` (bloquear salida) y `RePág`/`AvPág` para pasar diapositivas o páginas.

## Tabla de atajos

### En vivo

| Acción | Atajo por defecto |
| --- | --- |
| Anterior (diapositiva / página) | `RePág` |
| Siguiente (diapositiva / página) | `AvPág` |
| Quitar texto | `F1` |
| Quitar fondo | `F2` |
| Quitar overlay | `F3` |
| Congelar / descongelar salida | `F4` |
| Borrar todo | `F5` |
| Mostrar aviso en Público | *(sin asignar)* |
| Quitar avisos | `F6` |
| Bloquear / desbloquear salida | `F7` |
| Abrir / cerrar salida Público | `Ctrl+Shift+P` |
| Abrir / cerrar Stage Display | `Ctrl+Shift+S` |
| Enviar a todas las pantallas | *(sin asignar)* |
| Enviar solo a Público | *(sin asignar)* |
| Enviar solo a LAN | *(sin asignar)* |
| Enviar solo a Stage | *(sin asignar)* |

### Ver

| Acción | Atajo por defecto |
| --- | --- |
| Desplegar / plegar las secciones | `Ctrl+B` |

### Navegación

| Acción | Atajo por defecto |
| --- | --- |
| Ir a Biblioteca | `Ctrl+1` |
| Ir a Canciones | `Ctrl+2` |
| Ir a Biblia | `Ctrl+3` |
| Ir a Multimedia | `Ctrl+4` |
| Ir a Música | `Ctrl+5` |
| Ir a Documentos | `Ctrl+6` |
| Ir a Estilos | `Ctrl+7` |
| Ir a Pantallas y salas | `Ctrl+8` |
| Ir a Red | `Ctrl+9` |
| Ir a Shaders y EQ | *(sin asignar)* |
| Ir a Transiciones | *(sin asignar)* |
| Ir a Overlays | *(sin asignar)* |
| Ir a Tiles | *(sin asignar)* |
| Ir a Captura | *(sin asignar)* |
| Ir a Pads | *(sin asignar)* |
| Ir a Avisos | *(sin asignar)* |
| Ir a Ajustes | `Ctrl+,` |
| Ir a Ayuda | *(sin asignar)* |
| Ir a Consola de diagnóstico | *(sin asignar)* |

### Archivo y edición

| Acción | Atajo por defecto |
| --- | --- |
| Cultos y plantillas | `Ctrl+Shift+O` |
| Guardar culto | `Ctrl+S` |
| Nueva canción | `Ctrl+N` |
| Importar archivo | `Ctrl+O` |
| Importar Biblia | *(sin asignar)* |
| Importar documento / PDF | *(sin asignar)* |
| Importar música | *(sin asignar)* |
| Importar fondo | *(sin asignar)* |
| Importar overlay PNG | *(sin asignar)* |
| Escanear bibliotecas | `Ctrl+R` |
| Añadir selección a la cola | `Ctrl+Intro` |
| Vaciar cola de letras | *(sin asignar)* |
| Editar canción seleccionada | `Ctrl+E` |
| Guardar versículo en favoritos | `Ctrl+D` |
| Nuevo estilo de texto | *(sin asignar)* |
| Nuevo overlay de reloj | *(sin asignar)* |
| Nuevo overlay en lienzo | *(sin asignar)* |

### Red y herramientas

| Acción | Atajo por defecto |
| --- | --- |
| Iniciar / detener transmisión LAN | `Ctrl+Shift+L` |
| Iniciar / detener Chat LAN | *(sin asignar)* |
| Iniciar / detener control celular | *(sin asignar)* |
| Abrir Atajos de teclado | *(sin asignar)* |
| Modo rendimiento | *(sin asignar)* |
| Liberar memoria caché | *(sin asignar)* |

## Atajos de otras partes de la app

- `Esc`: sale de la proyección a pantalla completa (Público y Stage).
- Los atajos de la fila *Navegación* con `Ctrl+1` … `Ctrl+9` coinciden con el orden de las secciones.
