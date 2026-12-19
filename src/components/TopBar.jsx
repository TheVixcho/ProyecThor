import { useEffect, useRef, useState } from 'react'
import { LINKS } from '../links'
import { IconGithub } from './Icons'
import { useGithub } from './githubApi'

const T = {
  es: { branches: 'Ramas', issues: 'Issues', newIssue: 'Nuevo issue', all: 'Ver todas las ramas', loading: 'Cargando…', error: 'No se pudieron cargar las ramas', hint: { main: 'Estable', beta: 'Pruebas', experimental: 'Experimental', web: 'Sitio web' } },
  en: { branches: 'Branches', issues: 'Issues', newIssue: 'New issue', all: 'View all branches', loading: 'Loading…', error: 'Could not load the branches', hint: { main: 'Stable', beta: 'Testing', experimental: 'Experimental', web: 'Website' } },
  pt: { branches: 'Ramos', issues: 'Issues', newIssue: 'Novo issue', all: 'Ver todos os ramos', loading: 'Carregando…', error: 'Não foi possível carregar os ramos', hint: { main: 'Estável', beta: 'Testes', experimental: 'Experimental', web: 'Site' } },
}
const ORDER = ['main', 'beta', 'experimental', 'web']

function BranchMenu({ t }) {
  const [open, setOpen] = useState(false)
  const ref = useRef(null)
  const { data, error, loading } = useGithub('/branches', 30)

  useEffect(() => {
    if (!open) return undefined
    const onDown = (e) => { if (ref.current && !ref.current.contains(e.target)) setOpen(false) }
    const onKey = (e) => { if (e.key === 'Escape') setOpen(false) }
    document.addEventListener('mousedown', onDown)
    document.addEventListener('keydown', onKey)
    return () => {
      document.removeEventListener('mousedown', onDown)
      document.removeEventListener('keydown', onKey)
    }
  }, [open])

  const names = (data || []).map((b) => b.name).sort((a, b) => {
    const ia = ORDER.indexOf(a), ib = ORDER.indexOf(b)
    return (ia < 0 ? 99 : ia) - (ib < 0 ? 99 : ib) || a.localeCompare(b)
  })

  return (
    <div className="relative" ref={ref}>
      <button type="button" className="btn btn-ghost px-3 py-1.5 text-[13.5px]" aria-expanded={open} onClick={() => setOpen((v) => !v)}>
        <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true"><circle cx="6" cy="5" r="2.2" /><circle cx="6" cy="19" r="2.2" /><circle cx="18" cy="9" r="2.2" /><path d="M6 7.2v9.6M18 11.2c0 4-6 3-12 6.4" /></svg>
        {t.branches}
      </button>
      {open && (
        <div className="absolute top-[calc(100%+8px)] right-0 z-60 w-64 rounded-md border border-line-strong bg-white p-1.5 shadow-float" role="menu">
          {loading && <p className="px-3 py-2 text-[13px] text-dim">{t.loading}</p>}
          {error && <p className="px-3 py-2 text-[13px] text-dim">{t.error}</p>}
          {names.map((n) => (
            <a key={n} role="menuitem" href={`${LINKS.repo}/tree/${encodeURIComponent(n)}`} target="_blank" rel="noreferrer" onClick={() => setOpen(false)} className="flex items-center justify-between gap-2 rounded-sm px-3 py-2 text-[13.5px] hover:bg-soft">
              <strong className="font-semibold">{n}</strong>
              <span className="text-xs text-faint">{t.hint[n] || ''}</span>
            </a>
          ))}
          <a href={`${LINKS.repo}/branches`} target="_blank" rel="noreferrer" className="mt-0.5 block border-t border-line px-3 pt-2 pb-1 text-center text-xs font-semibold text-dim hover:text-blue">{t.all} →</a>
        </div>
      )}
    </div>
  )
}

export default function TopBar({ language }) {
  const t = T[language] || T.en
  return (
    <div className="sticky top-0 z-40 hidden items-center justify-end gap-2 border-b border-line bg-white/90 px-6 py-2 backdrop-blur lg:flex">
      <a className="btn btn-ghost px-3 py-1.5 text-[13.5px]" href={LINKS.repo} target="_blank" rel="noreferrer">
        <IconGithub width={15} height={15} /> GitHub
      </a>
      <BranchMenu t={t} />
      <a className="btn btn-ghost px-3 py-1.5 text-[13.5px]" href="#issues">{t.issues}</a>
      <a className="btn btn-primary px-3 py-1.5 text-[13.5px]" href="#issues">{t.newIssue}</a>
    </div>
  )
}
