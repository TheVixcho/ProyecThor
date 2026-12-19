import {
  IconLayers,
  IconDualScreen,
  IconLibrary,
  IconOverlay,
  IconBroadcast,
  IconBolt,
  IconPalette,
  IconConvert,
  IconQueue,
  IconMobile,
} from './Icons'

import SectionHead from './SectionHead'
import { CARD_TEXT, CARD_TITLE, ICON_POP, ICON_TILE } from './ui'

export default function Features({ strings }) {
  const featureIcons = [
    IconLayers,
    IconDualScreen,
    IconLibrary,
    IconOverlay,
    IconBroadcast,
    IconBolt,
    IconPalette,
    IconConvert,
    IconQueue,
    IconMobile,
  ]
  const features = strings.features.map((feature, index) => ({
    ...feature,
    icon: featureIcons[index % featureIcons.length],
  }))

  return (
    <section id="caracteristicas" className="section">
      <div className="page-container">
        <SectionHead heading={strings.featuresHeading} lead={strings.featuresLead} />

        <div className="grid grid-cols-3 gap-px overflow-hidden rounded-lg border border-line bg-line tablet:grid-cols-1">
          {features.map(({ icon: Icon, title, text }) => (
            <div className="group bg-bg p-7" key={title}>
              <div className={ICON_TILE}>
                <Icon width={22} height={22} className={ICON_POP} />
              </div>
              <h3 className={CARD_TITLE}>{title}</h3>
              <p className={CARD_TEXT}>{text}</p>
            </div>
          ))}
        </div>
      </div>
    </section>
  )
}
