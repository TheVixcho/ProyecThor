import { useState } from 'react'
import SectionHead from './SectionHead'
import { IconBolt, IconDualScreen, IconLayers, IconBroadcast } from './Icons'

const PILL_ICONS = [IconBolt, IconBroadcast, IconLayers, IconDualScreen]
const PILL_ANIMS = [
  'animate-icon-bolt',
  'animate-icon-wave',
  'animate-icon-float',
  'animate-icon-pulse',
]

export default function Showcase({ strings }) {
  const { showcase } = strings
  const [activeId, setActiveId] = useState(showcase.shots[0].id)
  const active = showcase.shots.find((s) => s.id === activeId) || showcase.shots[0]

  return (
    <section className="section section-alt">
      <div className="page-container">
        <SectionHead heading={showcase.heading} lead={showcase.lead} />

        <div className="grid grid-cols-[280px_1fr] items-start gap-6 tablet:grid-cols-1">
          <div className="flex flex-col gap-3 tablet:flex-row tablet:overflow-x-auto tablet:pb-1" role="tablist">
            {showcase.shots.map((shot) => (
              <button
                type="button"
                role="tab"
                aria-selected={shot.id === active.id}
                className={`flex w-full cursor-pointer items-start gap-3 rounded-md border bg-bg p-4 text-left transition duration-[180ms] hover:translate-x-0.5 tablet:w-auto tablet:flex-none tablet:px-3.5 tablet:py-2.5 ${
                  shot.id === active.id
                    ? 'border-blue bg-white shadow-[0_8px_22px_-10px_rgba(26,86,219,0.25)]'
                    : 'border-line hover:border-line-strong'
                }`}
                key={shot.id}
                onClick={() => setActiveId(shot.id)}
              >
                <span>
                  <strong className="block text-[14.5px] font-bold text-ink">{shot.tab}</strong>
                  <span className="mt-1 block text-[12.5px] leading-[1.45] text-dim tablet:hidden">{shot.title}</span>
                </span>
              </button>
            ))}
          </div>

          <figure className="m-0 overflow-hidden rounded-lg border border-line bg-bg shadow-float">
            <div className="overflow-hidden bg-[#111318] leading-[0]">
              <img
                key={active.id}
                className="block h-auto w-full animate-fade-slide motion-reduce:animate-none"
                src={`screenshots/${active.id}.webp`}
                alt={active.alt}
                width="1600"
                height="863"
                loading="lazy"
              />
            </div>
            <figcaption className="border-t border-line bg-bg px-6 py-5">
              <h3 className="text-[17px] font-bold text-ink">{active.title}</h3>
              <p className="mt-1.5 text-[14.5px] leading-[1.6] text-dim">{active.text}</p>
            </figcaption>
          </figure>
        </div>

        <div className="mt-10 grid grid-cols-4 gap-4 tablet:grid-cols-2 phone:grid-cols-1">
          {showcase.pills.map((pill, idx) => {
            const Icon = PILL_ICONS[idx % PILL_ICONS.length]
            const animClass = PILL_ANIMS[idx % PILL_ANIMS.length]
            return (
              <div
                className="flex items-center gap-3 rounded-md border border-line bg-bg p-4 shadow-card transition duration-200 hover:-translate-y-0.5 hover:border-blue hover:shadow-[0_8px_20px_-8px_rgba(26,86,219,0.18)]"
                key={pill.label}
              >
                <div className="flex size-10 min-w-10 items-center justify-center rounded-md border border-blue/16 bg-blue/8 text-blue">
                  <Icon width={20} height={20} className={`${animClass} motion-reduce:animate-none`} />
                </div>
                <div>
                  <strong className="block text-sm font-bold text-ink">{pill.label}</strong>
                  <span className="mt-0.5 block text-[12.5px] text-dim">{pill.desc}</span>
                </div>
              </div>
            )
          })}
        </div>
      </div>
    </section>
  )
}
