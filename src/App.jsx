import { useEffect, useState } from 'react'
import Navbar from './components/Navbar'
import Hero from './components/Hero'
import Showcase from './components/Showcase'
import Philosophy from './components/Philosophy'
import Features from './components/Features'
import Platforms from './components/Platforms'
import DownloadCta from './components/DownloadCta'
import Community from './components/Community'
import Footer from './components/Footer'
import FloatingIsland from './components/FloatingIsland'
import DocsApp from './docs/DocsApp'
import { parseDocsHash } from './docs/content'
import { LANGUAGES, defaultLanguage, languageLabels, translations } from './translations'

const routeNames = ['home', 'caracteristicas', 'plataformas', 'comunidad']

function getRouteFromHash() {
  if (typeof window === 'undefined') return 'home'
  if (parseDocsHash() !== null) return 'docs'
  const hash = window.location.hash.slice(1)
  return routeNames.includes(hash) ? hash : 'home'
}

function App() {
  const [route, setRoute] = useState(getRouteFromHash)
  const [language, setLanguage] = useState(() => {
    if (typeof window === 'undefined') return defaultLanguage
    const saved = window.localStorage.getItem('proyecthorLanguage')
    return saved && LANGUAGES.includes(saved) ? saved : defaultLanguage
  })
  const strings = translations[language]

  useEffect(() => {
    const onHashChange = () => setRoute(getRouteFromHash())
    window.addEventListener('hashchange', onHashChange)
    return () => window.removeEventListener('hashchange', onHashChange)
  }, [])

  useEffect(() => {
    if (typeof window !== 'undefined') {
      window.localStorage.setItem('proyecthorLanguage', language)
    }
  }, [language])

  return (
    <>
      {route !== 'docs' && (
        <Navbar
          strings={strings}
          language={language}
          setLanguage={setLanguage}
          labels={languageLabels}
        />
      )}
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
        {route === 'docs' && <DocsApp
            pageKey={parseDocsHash() ?? ''}
            language={language}
            setLanguage={setLanguage}
            labels={languageLabels}
            links={strings.nav.links}
          />}
      </main>
      <Footer strings={strings} />
      {route !== 'docs' && <FloatingIsland strings={strings} />}
    </>
  )
}

export default App
