import { LINKS } from '../links'
import { IconArrowRight } from './Icons'
import OsDownloadCta from './OsDownloadCta'

export default function Hero({ strings }) {
  const { hero } = strings
  const shot = strings.showcase.shots[0]

  return (
    <section id="home" className="hero">
      <div className="hero-glow" aria-hidden="true" />

      <div className="container hero-inner">
        <div className="hero-copy">
          <h1>
            {hero.titlePrefix} <span className="text-gradient">{hero.titleHighlight}</span>
          </h1>
          <p className="hero-lead">{hero.lead}</p>

          <div className="hero-actions">
            <OsDownloadCta variant="buttons" />
            <a className="btn btn-outline btn-lg" href={LINKS.repo} target="_blank" rel="noreferrer">
              {hero.github}
              <IconArrowRight width={18} height={18} />
            </a>
          </div>
        </div>

        <div className="hero-visual">
          <div className="app-frame">
            <div className="app-frame-bar">
              <div className="app-frame-dots" aria-hidden="true">
                <span className="app-dot red" />
                <span className="app-dot amber" />
                <span className="app-dot green" />
              </div>
              <span className="app-frame-title">{hero.windowTitle}</span>
              <span className="live-pill">
                <span className="live-dot" />
                {hero.liveLabel}
              </span>
            </div>
            <img
              className="app-frame-shot"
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
