import { LINKS } from '../links'
import { IconArrowRight } from './Icons'
import OsDownloadCta from './OsDownloadCta'

export default function Hero({ strings }) {
  const { hero } = strings
  const shot = strings.showcase.shots[0]

  return (
    <section
      id="home"
      className="relative flex items-center border-b border-line bg-linear-to-b from-white to-[#f8fafc] pt-[72px] pb-[88px] phone:pt-12 phone:pb-[72px]"
    >
      <div
        className="pointer-events-none absolute inset-x-0 top-0 h-[460px] bg-[radial-gradient(55%_65%_at_50%_0%,rgba(26,86,219,0.08),transparent_72%)]"
        aria-hidden="true"
      />

      <div className="page-container relative flex flex-col items-center justify-center gap-14 text-center">
        <div className="mx-auto max-w-[820px] tablet:text-left">
          <h1 className="mb-[22px] text-[clamp(42px,6vw,68px)] leading-[1.08] font-bold tracking-[-0.025em]">
            {hero.titlePrefix} <span className="bg-linear-to-r from-blue to-mint bg-clip-text text-transparent">{hero.titleHighlight}</span>
          </h1>
          <p className="mx-auto max-w-[680px] text-[clamp(17px,2vw,20px)] leading-[1.65] text-dim">{hero.lead}</p>

          <div className="mt-9 flex flex-wrap justify-center gap-3.5 phone:flex-col phone:items-stretch">
            <OsDownloadCta variant="buttons" />
            <a className="btn btn-outline btn-lg" href={LINKS.repo} target="_blank" rel="noreferrer">
              {hero.github}
              <IconArrowRight width={18} height={18} />
            </a>
          </div>
        </div>

        <div className="relative w-full max-w-[1120px]">
          <div className="relative overflow-hidden rounded-lg border border-line-strong bg-[#14161a] shadow-float transition duration-250 hover:-translate-y-[3px] hover:shadow-[0_24px_48px_-18px_rgba(15,23,42,0.24)]">
            <div className="flex items-center justify-between gap-2.5 border-b border-white/8 bg-[#1c1f24] px-3.5 py-2.5">
              <div className="flex items-center gap-1.5" aria-hidden="true">
                <span className="size-[9px] rounded-full bg-[#ef4444]" />
                <span className="size-[9px] rounded-full bg-[#f59e0b]" />
                <span className="size-[9px] rounded-full bg-[#10b981]" />
              </div>
              <span className="truncate text-xs font-semibold text-[#cbd5e1]">{hero.windowTitle}</span>
              <span className="inline-flex items-center gap-1.5 rounded-full border border-[#10b981]/40 bg-[#10b981]/16 px-[9px] py-[3px] text-[11px] font-bold tracking-[0.04em] whitespace-nowrap text-[#34d399]">
                <span className="size-[7px] animate-live-blink rounded-full bg-[#10b981] motion-reduce:animate-none" />
                {hero.liveLabel}
              </span>
            </div>
            <img
              className="block h-auto w-full"
              src={`screenshots/${shot.id}.webp`}
              alt={shot.alt}
              width="1600"
              height="863"
              fetchpriority="high"
            />
          </div>
        </div>
      </div>
    </section>
  )
}
