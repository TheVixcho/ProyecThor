import { useEffect, useMemo, useRef, useState } from 'react'
import { LINKS } from '../links'
import { detectUserOS, detectWindowsArm64 } from '../utils/detectOs'
import { useLatestDownloads } from '../utils/releaseDownloads'
import { IconWindows, IconLinux, IconMac, IconDownload } from './Icons'

const OS_ITEMS = [
  { id: 'windows', label: 'Windows', Icon: IconWindows },
  { id: 'linux', label: 'Linux', Icon: IconLinux },
  { id: 'mac', label: 'Mac', Icon: IconMac },
]

function buildMetaLine(dl) {
  const parts = []
  if (dl?.tag) parts.push(dl.tag)
  if (dl?.sizeLabel) parts.push(dl.sizeLabel)
  return parts.join(' • ')
}


function DownloadMenu({ entries, onClose, className = 'left-0' }) {
  return (
    <div
      className={`absolute top-[calc(100%+8px)] z-80 flex min-w-[268px] flex-col gap-1 rounded-md border border-line-strong bg-bg p-1.5 text-left shadow-float ${className}`}
      role="menu"
    >
      {entries.map((entry) => (
        <a
          key={entry.key}
          className={`flex items-center gap-2.5 rounded-sm border border-transparent px-3 py-2.5 text-ink transition duration-[140ms] hover:border-blue/22 ${
            entry.recommended ? 'bg-blue/5' : 'hover:bg-blue/8'
          }`}
          href={entry.url}
          download
          onClick={onClose}
        >
          <span className="inline-flex size-[30px] shrink-0 items-center justify-center rounded-[7px] bg-blue/8 text-blue">
            <entry.Icon width={17} height={17} />
          </span>
          <span className="flex min-w-0 flex-1 flex-col">
            <strong className="text-[13.5px] leading-[1.25] font-bold">{entry.title}</strong>
            <span className="text-[11.5px] leading-[1.3] text-dim">{entry.meta}</span>
          </span>
          <IconDownload width={15} height={15} className="shrink-0 text-blue" />
        </a>
      ))}
      <a
        className="mt-0.5 border-t border-line px-3 pt-[7px] pb-[5px] text-center text-xs font-semibold text-dim hover:text-blue"
        href={LINKS.releases}
        target="_blank"
        rel="noreferrer"
        onClick={onClose}
      >
        GitHub Releases →
      </a>
    </div>
  )
}

export default function OsDownloadCta({ variant = 'buttons', label = 'Windows, Linux, Mac', className = '', menuClassName = 'right-0' }) {
  const downloads = useLatestDownloads()
  const [menuOpen, setMenuOpen] = useState(null)
  const [isWinArm64, setIsWinArm64] = useState(false)
  const wrapRef = useRef(null)

  const detectedOS = useMemo(() => detectUserOS(), [])

  const orderedItems = useMemo(() => {
    return [...OS_ITEMS].sort((a, b) => (a.id === detectedOS ? -1 : b.id === detectedOS ? 1 : 0))
  }, [detectedOS])

  const linuxOptions = [
    {
      key: 'linux',
      title: 'Linux (.AppImage)',
      meta: buildMetaLine(downloads.linux) || 'x86_64 Portable',
      url: downloads.linux.url,
    },
    {
      key: 'linux-flatpak',
      title: 'Linux (Flatpak)',
      meta: buildMetaLine(downloads['linux-flatpak']) || 'Flatpak bundle',
      url: downloads['linux-flatpak'].url,
    },
  ]

  const winOptions = useMemo(() => {
    const x64 = {
      key: 'win-x64',
      title: 'Windows x64 (.exe)',
      subtitle: 'PC estándar Intel / AMD',
      dl: downloads['win-x64'],
      recommended: !isWinArm64,
    }
    const arm = {
      key: 'win-arm64',
      title: 'Windows ARM64 (.exe)',
      subtitle: 'Snapdragon / Dispositivos ARM',
      dl: downloads['win-arm64'],
      recommended: isWinArm64,
    }
    return isWinArm64 ? [arm, x64] : [x64, arm]
  }, [downloads, isWinArm64])

  useEffect(() => {
    let active = true
    if (detectedOS === 'windows') {
      detectWindowsArm64().then((arm) => {
        if (active) setIsWinArm64(arm)
      })
    }
    return () => {
      active = false
    }
  }, [detectedOS])

  useEffect(() => {
    if (!menuOpen) return undefined
    const onPointerDown = (e) => {
      if (wrapRef.current && !wrapRef.current.contains(e.target)) {
        setMenuOpen(null)
      }
    }
    const onKeyDown = (e) => {
      if (e.key === 'Escape') setMenuOpen(null)
    }
    document.addEventListener('mousedown', onPointerDown)
    document.addEventListener('keydown', onKeyDown)
    return () => {
      document.removeEventListener('mousedown', onPointerDown)
      document.removeEventListener('keydown', onKeyDown)
    }
  }, [menuOpen])

  if (variant === 'compact') {
    const quickEntries = orderedItems.flatMap(({ id, Icon }) => {
      if (id === 'windows') {
        return winOptions.map((opt) => ({
          key: opt.key,
          title: opt.title,
          meta: buildMetaLine(opt.dl) || opt.subtitle,
          url: opt.dl.url,
          Icon,
        }))
      }
      if (id === 'linux') {
        return linuxOptions.map((opt) => ({ ...opt, Icon }))
      }
      return [{
        key: 'mac',
        title: 'macOS Silicon (.dmg)',
        meta: buildMetaLine(downloads.mac) || 'Apple M1–M4',
        url: downloads.mac.url,
        Icon,
      }]
    })

    return (
      <div className={`relative inline-flex ${className}`.trim()} ref={wrapRef}>
        <button
          type="button"
          className="btn btn-primary gap-2.5 px-[15px] py-2.5 flex-1"
          aria-expanded={menuOpen === 'compact'}
          aria-label={label}
          title={orderedItems.map((i) => i.label).join(' • ')}
          onClick={() => setMenuOpen((v) => (v === 'compact' ? null : 'compact'))}
        >
          {orderedItems.map(({ id, Icon }) => (
            <Icon key={id} width={16} height={16} />
          ))}
        </button>

        {menuOpen === 'compact' && (
          <DownloadMenu
            entries={quickEntries}
            onClose={() => setMenuOpen(null)}
            className={menuClassName}
          />
        )}
      </div>
    )
  }

  return (
    <div className={`relative inline-flex justify-center phone:w-full ${className}`.trim()} ref={wrapRef}>
      <div className="inline-flex flex-wrap justify-center gap-2.5 phone:grid phone:w-full phone:grid-cols-3 phone:gap-2">
        {orderedItems.map(({ id, label: osLabel, Icon }, index) => {
          const btnClass = `btn btn-lg gap-[9px] px-[22px] phone:px-2.5 phone:py-3 phone:text-sm ${
            index === 0
              ? 'btn-primary shadow-[0_8px_22px_-6px_rgba(26,86,219,0.45)]'
              : 'btn-outline bg-bg hover:bg-blue/8'
          }`
          if (id === 'windows') {
            return (
              <div key={id} className="relative inline-flex phone:static phone:w-full">
                <button
                  type="button"
                  className={`${btnClass} phone:w-full`}
                  aria-expanded={menuOpen === 'windows'}
                  aria-label="Windows (x64 / ARM64)"
                  title="Windows x64 / ARM64"
                  onClick={() => setMenuOpen((v) => (v === 'windows' ? null : 'windows'))}
                >
                  <Icon width={19} height={19} />
                  <span>{osLabel}</span>
                  <span className="ml-0.5 text-xs opacity-85" aria-hidden="true">▾</span>
                </button>

                {menuOpen === 'windows' && (
                  <DownloadMenu
                    entries={winOptions.map((opt) => ({
                      key: opt.key,
                      title: opt.title,
                      meta: buildMetaLine(opt.dl) || opt.subtitle,
                      url: opt.dl.url,
                      Icon: IconWindows,
                      recommended: opt.recommended,
                    }))}
                    onClose={() => setMenuOpen(null)}
                    className="left-0 phone:right-0 phone:w-full phone:min-w-0"
                  />
                )}
              </div>
            )
          }

          if (id === 'linux') {
            return (
              <div key={id} className="relative inline-flex phone:static phone:w-full">
                <button
                  type="button"
                  className={`${btnClass} phone:w-full`}
                  aria-expanded={menuOpen === 'linux'}
                  aria-label="Linux (AppImage / Flatpak)"
                  title="Linux AppImage / Flatpak"
                  onClick={() => setMenuOpen((v) => (v === 'linux' ? null : 'linux'))}
                >
                  <Icon width={19} height={19} />
                  <span>{osLabel}</span>
                  <span className="ml-0.5 text-xs opacity-85" aria-hidden="true">▾</span>
                </button>

                {menuOpen === 'linux' && (
                  <DownloadMenu
                    entries={linuxOptions.map((opt) => ({ ...opt, Icon: IconLinux, recommended: opt.key === 'linux' }))}
                    onClose={() => setMenuOpen(null)}
                    className="left-0 phone:right-0 phone:w-full phone:min-w-0"
                  />
                )}
              </div>
            )
          }

          const dl = downloads[id]
          const meta = buildMetaLine(dl)
          return (
            <a
              key={id}
              className={btnClass}
              href={dl.url}
              download
              aria-label={meta ? `${osLabel} (${meta})` : osLabel}
              title={meta ? `${osLabel} — ${meta}` : osLabel}
            >
              <Icon width={19} height={19} />
              <span>{osLabel}</span>
            </a>
          )
        })}
      </div>
    </div>
  )
}
