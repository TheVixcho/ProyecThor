// Carga todas las páginas Markdown de /docs (docs/<seccion>/<slug>.<idioma>.md) y arma el árbol.
const files = import.meta.glob('../../docs/**/*.md', { query: '?raw', import: 'default', eager: true })

// Orden y nombres de las secciones del explorador.
export const SECTIONS = [
  { id: 'start', es: 'Primeros pasos', en: 'Getting started' },
  { id: 'content', es: 'Contenido', en: 'Content' },
  { id: 'design', es: 'Diseño y en vivo', en: 'Design & live' },
  { id: 'outputs', es: 'Salidas y red', en: 'Outputs & network' },
  { id: 'guides', es: 'Guías paso a paso', en: 'Step-by-step guides' },
]

function parseFrontMatter(raw) {
  const m = raw.match(/^---\r?\n([\s\S]*?)\r?\n---\r?\n?([\s\S]*)$/)
  if (!m) return { meta: {}, body: raw }
  const meta = {}
  for (const line of m[1].split(/\r?\n/)) {
    const kv = line.match(/^(\w+):\s*(.*)$/)
    if (kv) meta[kv[1]] = kv[2].replace(/^["']|["']$/g, '')
  }
  return { meta, body: m[2] }
}

const pages = {} // clave `${section}/${slug}` -> { section, slug, es:{...}, en:{...} }
for (const [path, raw] of Object.entries(files)) {
  const m = path.match(/docs\/([^/]+)\/([^/]+)\.(es|en)\.md$/)
  if (!m) continue
  const [, section, slug, lang] = m
  const key = `${section}/${slug}`
  const { meta, body } = parseFrontMatter(raw)
  pages[key] ||= { key, section, slug }
  pages[key][lang] = { title: meta.title || slug, description: meta.description || '', order: Number(meta.order) || 99, body }
}

export function getPage(key) {
  return pages[key] || null
}

// Devuelve la versión en el idioma pedido (pt cae a en).
export function localized(page, language) {
  const lang = language === 'es' ? 'es' : 'en'
  return page[lang] || page.es || page.en
}

export function getTree(language) {
  return SECTIONS.map((s) => ({
    ...s,
    label: s[language === 'es' ? 'es' : 'en'],
    pages: Object.values(pages)
      .filter((p) => p.section === s.id)
      .map((p) => ({ key: p.key, title: localized(p, language).title, order: localized(p, language).order }))
      .sort((a, b) => a.order - b.order),
  })).filter((s) => s.pages.length > 0)
}

export function flatList(language) {
  return getTree(language).flatMap((s) => s.pages.map((p) => ({ ...p, section: s.id, sectionLabel: s.label })))
}

export function searchIndex(language) {
  return Object.values(pages).map((p) => {
    const l = localized(p, language)
    return { key: p.key, title: l.title, description: l.description, text: l.body.toLowerCase(), section: p.section }
  })
}

// Rutas: #/docs (índice) y #/docs/<seccion>/<slug>
export function parseDocsHash() {
  const h = window.location.hash.replace(/^#\/?/, '')
  if (!h.startsWith('docs')) return null
  return h.replace(/^docs\/?/, '')
}

export const docsHref = (key = '') => (key ? `#/docs/${key}` : '#/docs')
