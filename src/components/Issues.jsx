import { useMemo, useState } from 'react'
import { LINKS } from '../links'
import { useGithub } from './githubApi'

const TEXT = {
  es: {
    title: 'Issues y comentarios',
    lead: 'Cuéntanos qué falla o qué te gustaría que hiciera ProyecThor. Se abre un issue en GitHub ya redactado; solo tienes que enviarlo con tu cuenta de GitHub.',
    kinds: { bug: 'Error', feature: 'Sugerencia', question: 'Pregunta' },
    labels: { bug: 'bug', feature: 'enhancement', question: 'question' },
    f: { title: 'Título', titlePh: 'Resumen en una frase', desc: 'Descripción', descPh: 'Qué pasó o qué necesitas', steps: 'Pasos para reproducirlo', stepsPh: '1. …\n2. …', version: 'Versión de ProyecThor', os: 'Sistema operativo', send: 'Crear issue en GitHub', note: 'No se envía nada desde esta página: se abre GitHub con el texto prellenado.' },
    listTitle: 'Issues abiertos', empty: 'No hay issues abiertos.', err: 'No se pudieron cargar los issues ahora mismo.', all: 'Ver todos en GitHub', comments: 'comentarios', loading: 'Cargando…',
    tpl: { desc: 'Descripción', steps: 'Pasos para reproducirlo', env: 'Entorno', version: 'Versión', os: 'Sistema operativo' },
  },
  en: {
    title: 'Issues & feedback',
    lead: 'Tell us what is broken or what you would like ProyecThor to do. A pre-written GitHub issue opens; you only need to submit it with your GitHub account.',
    kinds: { bug: 'Bug', feature: 'Suggestion', question: 'Question' },
    labels: { bug: 'bug', feature: 'enhancement', question: 'question' },
    f: { title: 'Title', titlePh: 'One-line summary', desc: 'Description', descPh: 'What happened or what you need', steps: 'Steps to reproduce', stepsPh: '1. …\n2. …', version: 'ProyecThor version', os: 'Operating system', send: 'Create issue on GitHub', note: 'Nothing is sent from this page: GitHub opens with the text pre-filled.' },
    listTitle: 'Open issues', empty: 'There are no open issues.', err: 'Could not load the issues right now.', all: 'View all on GitHub', comments: 'comments', loading: 'Loading…',
    tpl: { desc: 'Description', steps: 'Steps to reproduce', env: 'Environment', version: 'Version', os: 'Operating system' },
  },
  pt: {
    title: 'Issues e feedback',
    lead: 'Conte o que não funciona ou o que gostaria que o ProyecThor fizesse. Abre-se um issue do GitHub já redigido; basta enviá-lo com a sua conta do GitHub.',
    kinds: { bug: 'Erro', feature: 'Sugestão', question: 'Pergunta' },
    labels: { bug: 'bug', feature: 'enhancement', question: 'question' },
    f: { title: 'Título', titlePh: 'Resumo numa frase', desc: 'Descrição', descPh: 'O que aconteceu ou o que precisa', steps: 'Passos para reproduzir', stepsPh: '1. …\n2. …', version: 'Versão do ProyecThor', os: 'Sistema operacional', send: 'Criar issue no GitHub', note: 'Nada é enviado desta página: o GitHub abre com o texto preenchido.' },
    listTitle: 'Issues abertos', empty: 'Não há issues abertos.', err: 'Não foi possível carregar os issues agora.', all: 'Ver todos no GitHub', comments: 'comentários', loading: 'Carregando…',
    tpl: { desc: 'Descrição', steps: 'Passos para reproduzir', env: 'Ambiente', version: 'Versão', os: 'Sistema operacional' },
  },
}

function guessOs() {
  const ua = navigator.userAgent
  if (/Windows/i.test(ua)) return 'Windows'
  if (/Mac/i.test(ua)) return 'macOS'
  if (/Linux|X11/i.test(ua)) return 'Linux'
  return ''
}

const input = 'w-full rounded-md border border-line-strong bg-white px-3 py-2 text-[14.5px] text-ink outline-none focus:border-blue focus:shadow-[0_0_0_3px_rgba(26,86,219,0.15)]'

export default function Issues({ language }) {
  const t = TEXT[language] || TEXT.en
  const [kind, setKind] = useState('bug')
  const [form, setForm] = useState({ title: '', desc: '', steps: '', version: '', os: guessOs() })
  const set = (k) => (e) => setForm((f) => ({ ...f, [k]: e.target.value }))
  const { data, error, loading } = useGithub('/issues?state=open', 15)
  const issues = (data || []).filter((i) => !i.pull_request)

  const href = useMemo(() => {
    const parts = [`### ${t.tpl.desc}\n${form.desc || '-'}`]
    if (kind === 'bug') parts.push(`### ${t.tpl.steps}\n${form.steps || '-'}`)
    parts.push(`### ${t.tpl.env}\n- ${t.tpl.version}: ${form.version || '-'}\n- ${t.tpl.os}: ${form.os || '-'}`)
    const q = new URLSearchParams({ title: form.title, body: parts.join('\n\n'), labels: t.labels[kind] })
    return `${LINKS.issues}/new?${q.toString()}`
  }, [form, kind, t])

  return (
    <section className="mx-auto max-w-[900px] px-5 pt-10 pb-16">
      <h1 className="text-[clamp(28px,3.6vw,38px)] font-bold tracking-[-0.02em]">{t.title}</h1>
      <p className="mt-3 max-w-[680px] text-[16px] leading-[1.6] text-dim">{t.lead}</p>

      <div className="mt-8 rounded-lg border border-line bg-soft p-6">
        <div className="mb-5 flex flex-wrap gap-2" role="tablist">
          {Object.keys(t.kinds).map((k) => (
            <button key={k} type="button" role="tab" aria-selected={kind === k} onClick={() => setKind(k)} className={`cursor-pointer rounded-full border px-4 py-1.5 text-[14px] font-semibold transition ${kind === k ? 'border-blue bg-blue text-white' : 'border-line-strong bg-white text-dim hover:border-blue hover:text-ink'}`}>
              {t.kinds[k]}
            </button>
          ))}
        </div>
        <div className="grid gap-4">
          <label className="grid gap-1.5 text-[13.5px] font-semibold">{t.f.title}
            <input className={input} value={form.title} onChange={set('title')} placeholder={t.f.titlePh} />
          </label>
          <label className="grid gap-1.5 text-[13.5px] font-semibold">{t.f.desc}
            <textarea className={`${input} min-h-28`} value={form.desc} onChange={set('desc')} placeholder={t.f.descPh} />
          </label>
          {kind === 'bug' && (
            <label className="grid gap-1.5 text-[13.5px] font-semibold">{t.f.steps}
              <textarea className={`${input} min-h-24`} value={form.steps} onChange={set('steps')} placeholder={t.f.stepsPh} />
            </label>
          )}
          <div className="grid grid-cols-2 gap-4 phone:grid-cols-1">
            <label className="grid gap-1.5 text-[13.5px] font-semibold">{t.f.version}
              <input className={input} value={form.version} onChange={set('version')} placeholder="1.0.0" />
            </label>
            <label className="grid gap-1.5 text-[13.5px] font-semibold">{t.f.os}
              <input className={input} value={form.os} onChange={set('os')} />
            </label>
          </div>
        </div>
        <div className="mt-6 flex flex-wrap items-center gap-4">
          <a className="btn btn-primary" href={href} target="_blank" rel="noreferrer">{t.f.send}</a>
          <span className="text-[12.5px] text-faint">{t.f.note}</span>
        </div>
      </div>

      <div className="mt-12">
        <div className="mb-4 flex items-baseline justify-between">
          <h2 className="text-[22px] font-bold">{t.listTitle}</h2>
          <a className="text-[13.5px] font-semibold text-blue" href={LINKS.issues} target="_blank" rel="noreferrer">{t.all} →</a>
        </div>
        {loading && <p className="text-dim">{t.loading}</p>}
        {error && <p className="text-dim">{t.err}</p>}
        {!loading && !error && issues.length === 0 && <p className="text-dim">{t.empty}</p>}
        <ul className="divide-y divide-line overflow-hidden rounded-lg border border-line">
          {issues.map((i) => (
            <li key={i.number}>
              <a href={i.html_url} target="_blank" rel="noreferrer" className="flex items-start justify-between gap-4 px-4 py-3 transition hover:bg-soft">
                <span className="min-w-0">
                  <strong className="block text-[14.5px] font-semibold">{i.title}</strong>
                  <span className="text-xs text-faint">#{i.number} · {new Date(i.created_at).toLocaleDateString(language)}</span>
                  {i.labels.slice(0, 3).map((l) => (
                    <span key={l.id} className="ml-2 rounded-full border border-line-strong px-2 py-px text-[11px] text-dim">{l.name}</span>
                  ))}
                </span>
                <span className="shrink-0 text-xs text-dim">{i.comments} {t.comments}</span>
              </a>
            </li>
          ))}
        </ul>
      </div>
    </section>
  )
}
