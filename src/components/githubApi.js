import { useEffect, useState } from 'react'

const API = 'https://api.github.com/repos/TheVixcho/ProyecThor'
const TTL = 10 * 60 * 1000

// Consulta pública (sin token) con caché en sessionStorage para no agotar el límite de la API.
export function useGithub(path, count = 30) {
  const [state, setState] = useState({ data: null, error: false, loading: true })
  useEffect(() => {
    const key = `gh:${path}`
    try {
      const cached = JSON.parse(sessionStorage.getItem(key) || 'null')
      if (cached && Date.now() - cached.t < TTL) {
        setState({ data: cached.d, error: false, loading: false })
        return undefined
      }
    } catch { /* caché ilegible: se ignora */ }
    const ctrl = new AbortController()
    fetch(`${API}${path}${path.includes('?') ? '&' : '?'}per_page=${count}`, { signal: ctrl.signal })
      .then((r) => (r.ok ? r.json() : Promise.reject(new Error(String(r.status)))))
      .then((d) => {
        try { sessionStorage.setItem(key, JSON.stringify({ t: Date.now(), d })) } catch { /* sin espacio */ }
        setState({ data: d, error: false, loading: false })
      })
      .catch((e) => {
        if (e.name !== 'AbortError') setState({ data: null, error: true, loading: false })
      })
    return () => ctrl.abort()
  }, [path, count])
  return state
}
