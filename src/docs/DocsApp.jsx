import { useEffect, useMemo, useRef, useState } from 'react'
import { docsHref, flatList, getPage, getTree, localized, searchIndex } from './content'
import { renderMarkdown } from './markdown'
import logo from '../assets/logo.png'
import { LINKS } from '../links'
import OsDownloadCta from '../components/OsDownloadCta'
import './docs.css'

const UI = {
  es: {
    title: 'Documentación',
    lead: 'Guía completa de ProyecThor: instalación, contenido, diseño, salidas y atajos. Todo lo que hace la app, explicado paso a paso.',
    search: 'Buscar en la documentación…',
    noResults: 'Sin resultados',
    onThisPage: 'En esta página',
    explorer: 'Explorador',
    prev: 'Anterior',
    next: 'Siguiente',
    home: 'Inicio',
    overview: 'Resumen',
    docs: 'Docs',
    related: 'En esta sección',
    notFound: 'Página no encontrada',
    backToIndex: 'Volver al índice',
    menu: 'Menú',
    pages: 'páginas',
    ptNote: 'La documentación está disponible en español e inglés.',
  },
  en: {
    title: 'Documentation',
    lead: 'The complete ProyecThor guide: installation, content, design, outputs and shortcuts. Everything the app does, explained step by step.',
    search: 'Search the docs…',
    noResults: 'No results',
    onThisPage: 'On this page',
    explorer: 'Explorer',
    prev: 'Previous',
    next: 'Next',
    home: 'Home',
    overview: 'Overview',
    docs: 'Docs',
    related: 'In this section',
    notFound: 'Page not found',
    backToIndex: 'Back to index',
    menu: 'Menu',
    pages: 'pages',
    ptNote: 'The documentation is available in Spanish and English.',
  },
}

function Explorer({ tree, activeKey, language, ui, onNavigate }) {
  const [query, setQuery] = useState('')
  const [open, setOpen] = useState(() => Object.fromEntries(tree.map((s) => [s.id, activeKey.startsWith(s.id + '/')])))
  const index = useMemo(() => searchIndex(language), [language])
  const results = useMemo(() => {
    const q = query.trim().toLowerCase()
    if (q.length < 2) return null
    return index
      .map((p) => {
        const inTitle = p.title.toLowerCase().includes(q)
        const pos = p.text.indexOf(q)
        if (!inTitle && pos < 0) return null
        const snippet = pos >= 0 ? '…' + p.text.slice(Math.max(0, pos - 40), pos + 80).replace(/[#*>`|\n]+/g, ' ') + '…' : p.description
        return { ...p, score: inTitle ? 0 : 1, snippet }
      })
      .filter(Boolean)
      .sort((a, b) => a.score - b.score)
      .slice(0, 12)
  }, [query, index])

  return (
    <nav className="docs-explorer" aria-label={ui.explorer}>
      <div className="docs-search">
        <input
          className="w-full rounded-md border border-line-strong bg-soft px-3 py-2 text-sm text-ink focus:border-blue focus:bg-white focus:outline-2 focus:outline-blue/15"
          type="search"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
          placeholder={ui.search}
          aria-label={ui.search}
        />
      </div>
      {results ? (
        <ul className="mt-3">
          {results.length === 0 && <li className="p-2.5 text-sm text-faint">{ui.noResults}</li>}
          {results.map((r) => (
            <li key={r.key}>
              <a
                className="block rounded-sm p-2.5 hover:bg-surface-2"
                href={docsHref(r.key)}
                onClick={() => {
                  setQuery('')
                  onNavigate()
                }}
              >
                <strong className="block text-sm">{r.title}</strong>
                <span className="mt-0.5 block text-xs leading-snug text-faint">{r.snippet}</span>
              </a>
            </li>
          ))}
        </ul>
      ) : (
        <div className="mt-3.5">
          <a href={docsHref()} className={`block rounded-sm px-2.5 py-1.5 text-sm font-semibold ${activeKey === '' ? 'bg-blue/10 text-blue' : 'text-dim hover:bg-surface-2'}`} onClick={onNavigate}>
            {ui.overview}
          </a>
          {tree.map((s) => (
            <div className="mt-2.5" key={s.id}>
              <button
                type="button"
                className="flex w-full cursor-pointer items-center gap-1.5 border-0 bg-transparent px-2.5 py-1.5 text-xs font-bold uppercase tracking-wider text-ink"
                aria-expanded={open[s.id]}
                onClick={() => setOpen((o) => ({ ...o, [s.id]: !o[s.id] }))}
              >
                <svg viewBox="0 0 24 24" width="14" height="14" className={`text-faint transition-transform ${open[s.id] ? 'rotate-90' : ''}`} aria-hidden="true">
                  <path d="M9 6l6 6-6 6" fill="none" stroke="currentColor" strokeWidth="2.4" strokeLinecap="round" strokeLinejoin="round" />
                </svg>
                {s.label}
              </button>
              {open[s.id] && (
                <ul className="ml-[15px] mt-0.5 border-l border-line pl-2.5">
                  {s.pages.map((p) => (
                    <li key={p.key}>
                      <a href={docsHref(p.key)} className={`block rounded-sm px-2.5 py-1.5 text-sm ${p.key === activeKey ? 'bg-blue/10 font-semibold text-blue' : 'text-dim hover:bg-surface-2 hover:text-ink'}`} onClick={onNavigate}>
                        {p.title}
                      </a>
                    </li>
                  ))}
                </ul>
              )}
            </div>
          ))}
        </div>
      )}
    </nav>
  )
}

function Toc({ toc, ui }) {
  const [active, setActive] = useState(toc[0]?.id)
  useEffect(() => {
    setActive(toc[0]?.id)
    const els = toc.map((t) => document.getElementById(t.id)).filter(Boolean)
    if (!els.length) return undefined
    const onScroll = () => {
      let cur = els[0].id
      for (const el of els) if (el.getBoundingClientRect().top < 120) cur = el.id
      setActive(cur)
    }
    onScroll()
    window.addEventListener('scroll', onScroll, { passive: true })
    return () => window.removeEventListener('scroll', onScroll)
  }, [toc])
  if (!toc.length) return null
  return (
    <aside className="sticky top-7 hidden max-h-[calc(100vh-56px)] overflow-y-auto text-[13.5px] xl:block" aria-label={ui.onThisPage}>
      <div className="mb-2.5 text-xs font-extrabold uppercase tracking-wider text-faint">{ui.onThisPage}</div>
      <ul className="border-l border-line">
        {toc.map((t) => (
          <li key={t.id}>
            <a
              className={`-ml-px block border-l-2 py-1 leading-snug ${t.depth === 3 ? 'pl-7 text-[13px]' : 'pl-3.5'} ${active === t.id ? 'border-blue font-semibold text-blue' : 'border-transparent text-dim hover:text-ink'}`}
              href="#"
              onClick={(e) => {
                e.preventDefault()
                document.getElementById(t.id)?.scrollIntoView({ behavior: 'smooth', block: 'start' })
              }}
            >
              {t.text}
            </a>
          </li>
        ))}
      </ul>
    </aside>
  )
}

function DocsHome({ tree, ui }) {
  return (
    <div className="col-span-full pb-5">
      <h1 className="text-3xl font-bold leading-tight tracking-tight md:text-4xl">{ui.title}</h1>
      <p className="mt-3 max-w-[70ch] text-[17px] leading-relaxed text-dim">{ui.lead}</p>
      <div className="mt-8 grid grid-cols-[repeat(auto-fill,minmax(280px,1fr))] gap-[18px]">
        {tree.map((s) => (
          <section className="rounded-lg border border-line bg-white px-[22px] py-5 shadow-card" key={s.id}>
            <h2 className="text-lg font-bold">{s.label}</h2>
            <p className="mb-3 mt-0.5 text-xs text-faint">
              {s.pages.length} {ui.pages}
            </p>
            <ul>
              {s.pages.map((p) => (
                <li key={p.key}>
                  <a className="block py-1 text-[15px] text-blue hover:underline" href={docsHref(p.key)}>{p.title}</a>
                </li>
              ))}
            </ul>
          </section>
        ))}
      </div>
    </div>
  )
}

function Article({ pageKey, language, ui, tree }) {
  const page = getPage(pageKey)
  const l = page ? localized(page, language) : null
  const rendered = useMemo(() => (l ? renderMarkdown(l.body, language) : null), [l, language])
  const ref = useRef(null)
  const list = useMemo(() => flatList(language), [language])

  useEffect(() => {
    window.scrollTo({ top: 0 })
  }, [pageKey])

  useEffect(() => {
    const el = ref.current
    if (!el) return undefined
    const onClick = (e) => {
      const a = e.target.closest('a[data-anchor]')
      if (!a) return
      e.preventDefault()
      document.getElementById(a.dataset.anchor)?.scrollIntoView({ behavior: 'smooth', block: 'start' })
    }
    el.addEventListener('click', onClick)
    return () => el.removeEventListener('click', onClick)
  }, [rendered])

  if (!page) {
    return (
      <div className="col-span-full">
        <h1 className="text-3xl font-bold">{ui.notFound}</h1>
        <p className="mt-3">
          <a className="text-blue underline" href={docsHref()}>{ui.backToIndex}</a>
        </p>
      </div>
    )
  }
  const sec = tree.find((s) => s.id === page.section)
  const i = list.findIndex((p) => p.key === pageKey)
  const prev = list[i - 1]
  const next = list[i + 1]
  const related = sec ? sec.pages.filter((p) => p.key !== pageKey) : []

  return (
    <>
      <article className="min-w-0 pb-5">
        <div className="mb-3.5 flex flex-wrap items-center gap-2 text-[13px] text-faint">
          <a className="text-blue" href={docsHref()}>{ui.docs}</a>
          <span>›</span>
          <span>{sec?.label}</span>
          <span>›</span>
          <strong className="font-semibold text-ink">{l.title}</strong>
        </div>
        <h1 className="text-3xl font-bold leading-tight tracking-tight md:text-4xl">{l.title}</h1>
        {l.description && <p className="mt-3 max-w-[70ch] text-[17px] leading-relaxed text-dim">{l.description}</p>}
        <div ref={ref} className="docs-body mt-7" dangerouslySetInnerHTML={{ __html: rendered.html }} />
        {related.length > 0 && (
          <div className="mt-11 rounded-lg border border-line bg-soft px-5 py-[18px]">
            <div className="text-xs font-extrabold uppercase tracking-wider text-faint">{ui.related}</div>
            <ul className="mt-2.5 flex flex-wrap gap-x-[18px] gap-y-2">
              {related.map((p) => (
                <li key={p.key}>
                  <a className="text-[15px] text-blue hover:underline" href={docsHref(p.key)}>{p.title}</a>
                </li>
              ))}
            </ul>
          </div>
        )}
        <div className="mt-7 grid grid-cols-2 gap-3.5">
          {prev ? (
            <a href={docsHref(prev.key)} className="block rounded-lg border border-line px-[18px] py-3.5 transition hover:border-blue hover:shadow-card">
              <span className="block text-xs text-faint">← {ui.prev}</span>
              <strong className="mt-1 block text-blue">{prev.title}</strong>
            </a>
          ) : (
            <span />
          )}
          {next ? (
            <a href={docsHref(next.key)} className="col-start-2 block rounded-lg border border-line px-[18px] py-3.5 text-right transition hover:border-blue hover:shadow-card">
              <span className="block text-xs text-faint">{ui.next} →</span>
              <strong className="mt-1 block text-blue">{next.title}</strong>
            </a>
          ) : (
            <span />
          )}
        </div>
      </article>
      <Toc toc={rendered.toc} ui={ui} />
    </>
  )
}

function SiteNav({ links, route, language, setLanguage, labels, onNavigate }) {
  return (
    <div className="mb-5 border-b border-line pb-4">
      <a href="#home" onClick={onNavigate} className="mb-4 flex items-center gap-2.5 text-[19px] font-bold tracking-[-0.01em]">
        <img src={logo} alt="" className="size-[34px] rounded-sm object-cover" />
        <span>ProyecThor</span>
      </a>
      <nav className="flex flex-col gap-0.5">
        {links.map((l) => {
          const active = l.href.startsWith('#/docs') ? route === 'docs' : l.href === `#${route}`
          return (
            <a
              key={l.href}
              href={l.href}
              onClick={onNavigate}
              className={`rounded-md px-2.5 py-1.5 text-[14.5px] transition-colors ${active ? 'bg-soft font-semibold text-blue' : 'text-dim hover:bg-soft hover:text-ink'}`}
            >
              {l.label}
            </a>
          )
        })}
      </nav>
      <select
        aria-label="Language"
        value={language}
        onChange={(e) => setLanguage(e.target.value)}
        className="mt-3 w-full cursor-pointer rounded-md border border-line-strong bg-soft px-2.5 py-1.5 text-[13px] font-semibold text-ink outline-none"
      >
        {Object.entries(labels).map(([code, label]) => (
          <option key={code} value={code}>{label}</option>
        ))}
      </select>
    </div>
  )
}

/* Barra lateral única del sitio: navegación + explorador de la documentación. */
export function SiteSidebar({ route, pageKey, language, setLanguage, labels, links, strings, onNavigate }) {
  const ui = UI[language === 'es' ? 'es' : 'en']
  const tree = useMemo(() => getTree(language), [language])
  return (
    <div className="pb-6">
      <SiteNav links={links} route={route} language={language} setLanguage={setLanguage} labels={labels} onNavigate={onNavigate} />
      <Explorer tree={tree} activeKey={pageKey} language={language} ui={ui} onNavigate={onNavigate} />
      {language === 'pt' && <p className="mt-[18px] text-xs text-faint">{UI.en.ptNote}</p>}
      <div className="mt-6 flex flex-col items-stretch gap-2 border-t border-line pt-4">
        <a className="btn btn-ghost" href={LINKS.repo} target="_blank" rel="noreferrer">{strings.nav.github}</a>
        <OsDownloadCta variant="compact" label={strings.nav.download} className="w-full" menuClassName="top-auto! bottom-[calc(100%+8px)] left-0 right-0 min-w-0!" />
      </div>
    </div>
  )
}

export default function DocsApp({ pageKey, language }) {
  const ui = UI[language === 'es' ? 'es' : 'en']
  const tree = useMemo(() => getTree(language), [language])
  return (
    <div className="mx-auto grid max-w-[1100px] min-w-0 grid-cols-1 items-start gap-x-10 px-5 pt-7 pb-16 xl:grid-cols-[minmax(0,1fr)_210px]">
      {pageKey === '' ? <DocsHome tree={tree} ui={ui} /> : <Article pageKey={pageKey} language={language} ui={ui} tree={tree} />}
    </div>
  )
}
