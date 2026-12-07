import { useState } from 'react'
import { IconBolt, IconDualScreen, IconLayers, IconBroadcast } from './Icons'

const PILL_ICONS = [IconBolt, IconBroadcast, IconLayers, IconDualScreen]
const PILL_ANIMS = ['icon-anim-bolt', 'icon-anim-wave', 'icon-anim-float', 'icon-anim-pulse']

export default function Showcase({ strings }) {
  const { showcase } = strings
  const [activeId, setActiveId] = useState(showcase.shots[0].id)
  const active = showcase.shots.find((s) => s.id === activeId) || showcase.shots[0]

  return (
    <section className="section section-alt showcase">
      <div className="container">
        <div className="section-head">
          <h2>{showcase.heading}</h2>
          <p className="section-lead">{showcase.lead}</p>
        </div>

        <div className="showcase-stage">
          <div className="showcase-tabs" role="tablist">
            {showcase.shots.map((shot) => (
              <button
                type="button"
                role="tab"
                aria-selected={shot.id === active.id}
                className={`showcase-tab${shot.id === active.id ? ' is-active' : ''}`}
                key={shot.id}
                onClick={() => setActiveId(shot.id)}
              >
                <span className="showcase-tab-copy">
                  <strong>{shot.tab}</strong>
                  <span>{shot.title}</span>
                </span>
              </button>
            ))}
          </div>

          <figure className="showcase-viewer">
            <div className="showcase-media-wrap">
              <img
                key={active.id}
                className="showcase-image"
                src={`screenshots/${active.id}.webp`}
                alt={active.alt}
                width="1600"
                height="863"
                loading="lazy"
              />
            </div>
            <figcaption className="showcase-caption">
              <h3>{active.title}</h3>
              <p>{active.text}</p>
            </figcaption>
          </figure>
        </div>

        <div className="engine-pills engine-pills-solo">
          {showcase.pills.map((pill, idx) => {
            const Icon = PILL_ICONS[idx % PILL_ICONS.length]
            const animClass = PILL_ANIMS[idx % PILL_ANIMS.length]
            return (
              <div className="engine-pill" key={pill.label}>
                <div className={`engine-pill-icon ${animClass}`}>
                  <Icon width={20} height={20} />
                </div>
                <div>
                  <strong>{pill.label}</strong>
                  <span>{pill.desc}</span>
                </div>
              </div>
            )
          })}
        </div>
      </div>
    </section>
  )
}
