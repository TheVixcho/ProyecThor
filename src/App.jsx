import { useEffect, useState } from 'react'
import logo from './assets/logo.png'
import { IconMenu, IconClose } from './components/Icons'
import Hero from './components/Hero'
import Showcase from './components/Showcase'
import Philosophy from './components/Philosophy'
import Features from './components/Features'
import Platforms from './components/Platforms'
import DownloadCta from './components/DownloadCta'
import Community from './components/Community'
import Issues from './components/Issues'
import TopBar from './components/TopBar'
import Footer from './components/Footer'
import FloatingIsland from './components/FloatingIsland'
import DocsApp, { SiteSidebar } from './docs/DocsApp'
import { parseDocsHash } from './docs/content'
import { LANGUAGES, defaultLanguage, languageLabels, translations } from './translations'

const routeNames = ['home', 'caracteristicas', 'plataformas', 'comunidad', 'issues']

function getRouteFromHash() {
  if (typeof window === 'undefined') return 'home'
  if (parseDocsHash() !== null) return 'docs'
  const hash = window.location.hash.slice(1)
  return routeNames.includes(hash) ? hash : 'home'
}

function App() {
  const [route, setRoute] = useState(getRouteFromHash)
  const [drawer, setDrawer] = useState(false)
  const [language, setLanguage] = useState(() => {
    if (typeof window === 'undefined') return defaultLanguage
    const saved = window.localStorage.getItem('proyecthorLanguage')
    return saved && LANGUAGES.includes(saved) ? saved : defaultLanguage
  })
  const strings = translations[language]

  useEffect(() => {
    const onHashChange = () => {
      setRoute(getRouteFromHash())
      window.scrollTo(0, 0)
    }
    window.addEventListener('hashchange', onHashChange)
    return () => window.removeEventListener('hashchange', onHashChange)
  }, [])

  useEffect(() => {
    if (typeof window !== 'undefined') {
      window.localStorage.setItem('proyecthorLanguage', language)
    }
  }, [language])

  const pageKey = parseDocsHash() ?? ''
  const closeDrawer = () => setDrawer(false)

  return (
    <div className="lg:grid lg:grid-cols-[290px_minmax(0,1fr)]">
      <header className="sticky top-0 z-40 flex h-14 items-center justify-between border-b border-line bg-white/95 px-4 backdrop-blur lg:hidden">
        <a href="#home" className="flex items-center gap-2.5 text-[16px] font-bold">
          <img src={logo} alt="" className="size-[28px] rounded-sm object-cover" />
          <span>ProyecThor</span>
        </a>
        <button
          type="button"
          className="inline-flex size-[38px] cursor-pointer items-center justify-center rounded-md border border-line bg-white text-ink"
          aria-label="Menu"
          onClick={() => setDrawer((v) => !v)}
        >
          {drawer ? <IconClose /> : <IconMenu />}
        </button>
      </header>

      <aside
        className={`z-30 overflow-y-auto border-r border-line bg-white px-5 pt-5 lg:sticky lg:top-0 lg:block lg:h-screen ${
          drawer ? 'fixed inset-x-0 top-14 bottom-0 block' : 'hidden'
        }`}
      >
        <SiteSidebar
          route={route}
          pageKey={pageKey}
          language={language}
          setLanguage={setLanguage}
          labels={languageLabels}
          links={strings.nav.links}
          strings={strings}
          onNavigate={closeDrawer}
        />
      </aside>

      <div className="min-w-0">
        <TopBar language={language} />
        <main>
          {route === 'home' && (
            <>
              <Hero strings={strings} />
              <Showcase strings={strings} />
              <Philosophy strings={strings} />
              <DownloadCta strings={strings} />
            </>
          )}

          {route === 'caracteristicas' && <Features strings={strings} />}
          {route === 'plataformas' && <Platforms strings={strings} />}
          {route === 'comunidad' && <Community strings={strings} />}
          {route === 'issues' && <Issues language={language} />}
          {route === 'docs' && <DocsApp pageKey={pageKey} language={language} />}
        </main>
        <Footer strings={strings} />
      </div>
      {route !== 'docs' && <FloatingIsland strings={strings} />}
    </div>
  )
}

export default App
