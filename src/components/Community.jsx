import { LINKS } from '../links'
import SectionHead from './SectionHead'
import { CARD_TEXT, CARD_TITLE, ICON_POP, ICON_TILE } from './ui'
import { IconDiscord, IconWhatsapp, IconGithub, IconHeart, IconArrowRight } from './Icons'

export default function Community({ strings }) {
  const { community } = strings
  const channels = [
    {
      icon: IconDiscord,
      title: community.channels.discord.title,
      text: community.channels.discord.text,
      href: LINKS.discord,
      cta: community.channels.discord.cta,
    },
    {
      icon: IconWhatsapp,
      title: community.channels.whatsapp.title,
      text: community.channels.whatsapp.text,
      href: LINKS.whatsapp,
      cta: community.channels.whatsapp.cta,
    },
    {
      icon: IconGithub,
      title: community.channels.github.title,
      text: community.channels.github.text,
      href: LINKS.repo,
      cta: community.channels.github.cta,
    },
  ]

  return (
    <section id="comunidad" className="section section-alt">
      <div className="page-container">
        <SectionHead heading={community.heading} lead={community.lead} />

        <div className="mb-10 grid grid-cols-3 gap-px overflow-hidden rounded-lg border border-line bg-line tablet:grid-cols-1">
          {channels.map((c) => (
            <a
              className="group flex flex-col gap-1 bg-bg p-[26px] transition-colors duration-150 hover:bg-surface-2"
              key={c.title} href={c.href} target="_blank" rel="noreferrer">
              <div className={ICON_TILE}>
                <c.icon width={22} height={22} className={ICON_POP} />
              </div>
              <h3 className={CARD_TITLE}>{c.title}</h3>
              <p className={CARD_TEXT}>{c.text}</p>
              <span className="mt-3.5 inline-flex items-center gap-1.5 text-[13.5px] font-bold text-blue">
                {c.cta}
                <IconArrowRight width={16} height={16} />
              </span>
            </a>
          ))}
        </div>

        <div className="group flex items-center gap-[18px] rounded-lg border border-line bg-soft px-7 py-6 phone:flex-col phone:text-center">
          <div className="flex size-11 min-w-11 items-center justify-center rounded-md border border-coral/22 bg-coral/10 text-coral transition duration-250 group-hover:scale-[1.06] group-hover:bg-coral group-hover:text-white">
            <IconHeart width={22} height={22} className="group-hover:animate-icon-pop" />
          </div>
          <div className="flex-1">
            <h3 className="text-base font-bold">{community.donateTitle}</h3>
            <p className="mt-0.5 text-[14px] text-dim">{community.donateText}</p>
          </div>
          <a className="btn btn-primary" href={LINKS.kofi} target="_blank" rel="noreferrer">
            {community.donateCta}
          </a>
        </div>
      </div>
    </section>
  )
}
