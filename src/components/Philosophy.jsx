import SectionHead from './SectionHead'
import { CARD_TEXT, CARD_TITLE, ICON_POP, ICON_TILE } from './ui'
import { IconNoSub, IconUser, IconCode } from './Icons'

export default function Philosophy({ strings }) {
  const { philosophy } = strings
  const icons = [IconNoSub, IconUser, IconCode]

  return (
    <section className="section border-b border-line py-16">
      <div className="page-container">
        <SectionHead heading={philosophy.heading} lead={philosophy.lead} />

        <div className="grid grid-cols-3 gap-7 tablet:grid-cols-1">
          {philosophy.pillars.map((pillar, index) => {
            const Icon = icons[index] ?? IconCode
            return (
              <div className="group flex flex-col gap-2.5" key={pillar.title}>
                <div className={ICON_TILE}>
                  <Icon width={22} height={22} className={ICON_POP} />
                </div>
                <h3 className={CARD_TITLE}>{pillar.title}</h3>
                <p className={CARD_TEXT}>{pillar.text}</p>
              </div>
            )
          })}
        </div>
      </div>
    </section>
  )
}
