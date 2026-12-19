// Clases Tailwind compartidas entre secciones de la landing.

// Recuadro de icono que se invierte al pasar el ratón sobre el contenedor `group`.
export const ICON_TILE =
  'flex size-11 items-center justify-center rounded-md border border-blue/16 bg-blue/8 text-blue ' +
  'transition duration-250 ease-[cubic-bezier(0.22,1,0.36,1)] ' +
  'group-hover:-translate-y-[3px] group-hover:scale-[1.08] group-hover:bg-blue group-hover:text-white ' +
  'group-hover:shadow-[0_8px_18px_-6px_rgba(26,86,219,0.4)]'

// Icono (svg) que "salta" cuando se pasa el ratón sobre el contenedor `group`.
export const ICON_POP = 'group-hover:animate-icon-pop'

// Título de tarjeta y texto de tarjeta (philosophy / features / community).
export const CARD_TITLE = 'mt-1 text-[17px] font-bold'
export const CARD_TEXT = 'text-[14.5px] leading-[1.6] text-dim'
