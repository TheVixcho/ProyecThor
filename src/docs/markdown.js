import { Marked } from 'marked'

const CALLOUTS = {
  tip: { cls: 'tip', label: { es: 'Tip', en: 'Tip' } },
  nota: { cls: 'note', label: { es: 'Nota', en: 'Note' } },
  note: { cls: 'note', label: { es: 'Nota', en: 'Note' } },
  'atención': { cls: 'warn', label: { es: 'Atención', en: 'Warning' } },
  atencion: { cls: 'warn', label: { es: 'Atención', en: 'Warning' } },
  warning: { cls: 'warn', label: { es: 'Atención', en: 'Warning' } },
  importante: { cls: 'warn', label: { es: 'Importante', en: 'Important' } },
  important: { cls: 'warn', label: { es: 'Importante', en: 'Important' } },
}

function slugify(text) {
  return text
    .toLowerCase()
    .normalize('NFD')
    .replace(/[̀-ͯ]/g, '')
    .replace(/<[^>]+>/g, '')
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/(^-|-$)/g, '')
}

// Renderiza Markdown -> { html, toc }. Los blockquotes "> **Tip:** …" se vuelven avisos (callouts).
export function renderMarkdown(src, language) {
  const toc = []
  const used = new Set()
  const md = new Marked({ gfm: true, breaks: false })
  md.use({
    renderer: {
      heading({ tokens, depth }) {
        const text = this.parser.parseInline(tokens)
        const plain = tokens.map((t) => t.raw || t.text || '').join('')
        let id = slugify(plain) || 'seccion'
        let n = 2
        while (used.has(id)) id = `${slugify(plain)}-${n++}`
        used.add(id)
        if (depth === 2 || depth === 3) toc.push({ id, text: plain.replace(/[*_`]/g, ''), depth })
        return `<h${depth} id="${id}">${text}<a class="anchor" href="#" data-anchor="${id}" aria-label="#">#</a></h${depth}>`
      },
      blockquote({ tokens }) {
        const inner = this.parser.parse(tokens)
        const m = inner.match(/^\s*<p><strong>([^<:]+):?<\/strong>:?\s*/i)
        if (m) {
          const key = m[1].trim().toLowerCase()
          const c = CALLOUTS[key]
          if (c) {
            const body = inner.replace(m[0], '<p>')
            return `<aside class="callout callout-${c.cls}"><div class="callout-title">${c.label[language === 'es' ? 'es' : 'en']}</div>${body}</aside>`
          }
        }
        return `<blockquote>${inner}</blockquote>`
      },
      table({ header, rows }) {
        const th = header.map((c) => `<th>${this.parser.parseInline(c.tokens)}</th>`).join('')
        const tr = rows
          .map((r) => `<tr>${r.map((c) => `<td>${this.parser.parseInline(c.tokens)}</td>`).join('')}</tr>`)
          .join('')
        return `<div class="table-wrap"><table><thead><tr>${th}</tr></thead><tbody>${tr}</tbody></table></div>`
      },
    },
  })
  return { html: md.parse(src), toc }
}
