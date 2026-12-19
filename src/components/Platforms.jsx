import { useMemo } from 'react'
import { detectUserOS } from '../utils/detectOs'
import SectionHead from './SectionHead'
import { IconWindows, IconLinux, IconMac, IconMobile, IconCheck } from './Icons'

const OS_ICON_MAP = {
  windows: IconWindows,
  linux: IconLinux,
  mac: IconMac,
  android: IconMobile,
}

export default function Platforms({ strings }) {
  const detectedOS = useMemo(() => detectUserOS(), [])

  const orderedItems = useMemo(() => {
    return [...strings.platforms.items].sort((a, b) => {
      if (a.os === detectedOS) return -1
      if (b.os === detectedOS) return 1
      return 0
    })
  }, [strings.platforms.items, detectedOS])

  return (
    <section id="plataformas" className="section section-alt">
      <div className="page-container">
        <SectionHead heading={strings.platforms.heading} lead={strings.platforms.lead} />

        <div className="grid grid-cols-2 gap-5 tablet:grid-cols-1">
          {orderedItems.map((item) => {
            const Icon = OS_ICON_MAP[item.os] || IconWindows
            const isDetected = item.os === detectedOS
            return (
              <div
                className={`group rounded-lg border bg-bg p-[30px] ${
                  isDetected
                    ? 'border-blue/45 shadow-[0_12px_30px_-14px_rgba(26,86,219,0.25)]'
                    : 'border-line'
                }`}
                key={item.name}
              >
                <div className="mb-3.5 flex items-center gap-4">
                  <div className="flex size-[50px] items-center justify-center rounded-md border border-blue/16 bg-blue/8 text-blue transition duration-250 group-hover:scale-[1.06] group-hover:bg-blue group-hover:text-white">
                    <Icon width={26} height={26} className="group-hover:animate-icon-pop" />
                  </div>
                  <div className="min-w-0 flex-1">
                    <div className="flex flex-wrap items-center gap-2">
                      <h3 className="text-[18px] font-bold">{item.name}</h3>
                      {isDetected && strings.platforms.detectedBadge && (
                        <span className="rounded-full border border-blue/22 bg-blue/8 px-[9px] py-0.5 text-[11px] font-bold text-blue">{strings.platforms.detectedBadge}</span>
                      )}
                    </div>
                    <span className="mt-1 inline-flex items-center gap-1.5 text-[12.5px] font-semibold text-mint">
                      <IconCheck width={14} height={14} />
                      {item.status}
                    </span>
                  </div>
                </div>
                <p className="mb-2 text-[14px] leading-[1.6] text-dim">{item.note}</p>

                {item.tiers.map((tier) => (
                  <div className="mt-4 border-t border-line pt-4" key={tier.label}>
                    <span className="mb-3 block text-[11.5px] font-bold tracking-[0.06em] text-faint uppercase">{tier.label}</span>
                    <dl className="m-0 grid grid-cols-2 gap-x-5 gap-y-3">
                      {tier.specs.map(([k, v]) => (
                        <div key={k}>
                          <dt className="mb-[3px] text-xs tracking-[0.04em] text-faint uppercase">{k}</dt>
                          <dd className="m-0 text-[14px] font-semibold">{v}</dd>
                        </div>
                      ))}
                    </dl>
                  </div>
                ))}
              </div>
            )
          })}
        </div>
      </div>
    </section>
  )
}
