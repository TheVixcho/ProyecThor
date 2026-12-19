import { useEffect, useState } from 'react'
import logo from '../assets/logo.png'
import { LINKS } from '../links'
import { IconMenu, IconClose } from './Icons'
import OsDownloadCta from './OsDownloadCta'

function LangSelect({ id, value, onChange, labels, mobile = false }) {
  return (
    <div
      className={`relative inline-flex items-center after:pointer-events-none after:absolute after:top-1/2 after:right-[13px] after:size-[7px] after:translate-y-[-70%] after:rotate-45 after:border-r-[1.5px] after:border-b-[1.5px] after:border-dim after:content-[''] ${mobile ? 'mt-2' : ''}`}
    >
      <select
        id={id}
        value={value}
        onChange={onChange}
        className={`min-w-[110px] cursor-pointer appearance-none rounded-full border border-line-strong bg-soft py-[9px] pr-[30px] pl-3.5 text-[13.5px] font-semibold text-ink outline-none transition duration-150 hover:border-blue hover:bg-surface-2 focus-visible:border-blue focus-visible:shadow-[0_0_0_3px_rgba(26,86,219,0.18)] [&>option]:bg-white [&>option]:text-ink ${mobile ? 'w-full' : ''}`}
      >
        {Object.entries(labels).map(([code, label]) => (
          <option key={code} value={code}>
            {label}
          </option>
        ))}
      </select>
    </div>
  )
}

export default function Navbar({ strings, language, setLanguage, labels }) {
  const [scrolled, setScrolled] = useState(false)
  const [open, setOpen] = useState(false)

  useEffect(() => {
    const onScroll = () => setScrolled(window.scrollY > 12)
    onScroll()
    window.addEventListener('scroll', onScroll, { passive: true })
    return () => window.removeEventListener('scroll', onScroll)
  }, [])

  const links = strings.nav.links
  const docsActive = typeof window !== 'undefined' && window.location.hash.startsWith('#/docs')

  const mobileLink = 'py-2.5 text-[15px] text-dim'

  return (
    <header
      className={`sticky top-0 z-50 border-b backdrop-blur-[10px] transition duration-200 ${
        scrolled
          ? 'border-line bg-white/96 shadow-[0_4px_16px_-8px_rgba(15,23,42,0.1)]'
          : 'border-transparent bg-white/85'
      }`}
    >
      <div className="page-container flex h-[68px] items-center justify-between">
        <div className="flex items-center gap-9 tablet:gap-0">
          <a href="#home" className="flex items-center gap-2.5 text-[17px] font-bold tracking-[-0.01em]">
            <img src={logo} alt="ProyecThor logo" className="size-[30px] rounded-sm object-cover" />
            <span>ProyecThor</span>
          </a>

          <nav className="flex items-center gap-7 tablet:hidden">
            {links.map((l) => {
              const isDocs = l.href.startsWith('#/docs')
              const active = isDocs && docsActive
              return (
                <a
                  key={l.href}
                  href={l.href}
                  className={`text-[14.5px] font-medium transition-colors duration-150 hover:text-ink ${
                    active ? 'font-semibold text-blue' : 'text-dim'
                  }`}
                >
                  {l.label}
                </a>
              )
            })}
          </nav>
        </div>

        <div className="flex items-center gap-2.5 tablet:hidden">
          <label htmlFor="language-select" className="sr-only">
            {strings.floating.language}
          </label>
          <LangSelect
            id="language-select"
            value={language}
            onChange={(event) => setLanguage(event.target.value)}
            labels={labels}
          />
          <a className="btn btn-ghost" href={LINKS.repo} target="_blank" rel="noreferrer">
            {strings.nav.github}
          </a>
          <OsDownloadCta variant="compact" label={strings.nav.download} />
        </div>

        <button
          type="button"
          className="hidden size-[38px] cursor-pointer items-center justify-center rounded-md border border-transparent bg-transparent text-ink transition duration-150 hover:border-line hover:bg-surface-2 tablet:inline-flex"
          aria-label="Abrir menú"
          onClick={() => setOpen((v) => !v)}
        >
          {open ? <IconClose /> : <IconMenu />}
        </button>
      </div>

      {open && (
        <div className="hidden flex-col gap-1 border-t border-line bg-bg px-6 pt-3 pb-5 tablet:flex">
          {links.map((l) => (
            <a key={l.href} href={l.href} onClick={() => setOpen(false)} className={mobileLink}>
              {l.label}
            </a>
          ))}
          <a href={LINKS.repo} target="_blank" rel="noreferrer" className={mobileLink}>
            {strings.nav.github}
          </a>
          <OsDownloadCta variant="compact" label={strings.nav.download} className="mt-2.5" />
          <LangSelect
            value={language}
            onChange={(event) => setLanguage(event.target.value)}
            labels={labels}
            mobile
          />
        </div>
      )}
    </header>
  )
}
