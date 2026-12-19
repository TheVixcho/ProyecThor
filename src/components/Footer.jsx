import logo from '../assets/logo.png'
import { LINKS } from '../links'

const LINK = 'mb-2.5 block text-[14px] text-dim transition-colors duration-150 hover:text-ink'

export default function Footer({ strings }) {
  const year = new Date().getFullYear()
  const { footer } = strings

  return (
    <footer className="border-t border-line bg-soft pt-14">
      <div className="page-container flex flex-wrap justify-between gap-10 pb-10 tablet:flex-col">
        <div className="flex max-w-80 gap-3.5">
          <img src={logo} alt="" className="size-[30px] rounded-sm object-cover" />
          <div>
            <strong className="text-base">ProyecThor</strong>
            <p className="mt-1 text-[13.5px] leading-[1.6] text-faint">{footer.brandText}</p>
          </div>
        </div>

        <div className="flex gap-16 phone:gap-8">
          <div>
            <h4 className="mb-3.5 text-[13px] tracking-[0.05em] text-faint uppercase">{footer.project}</h4>
            <a className={LINK} href={LINKS.repo} target="_blank" rel="noreferrer">{footer.repo}</a>
            <a className={LINK} href={LINKS.releases} target="_blank" rel="noreferrer">{footer.releases}</a>
            <a className={LINK} href={LINKS.wiki} target="_blank" rel="noreferrer">{footer.wiki}</a>
            <a className={LINK} href={LINKS.issues} target="_blank" rel="noreferrer">{footer.issues}</a>
          </div>
          <div>
            <h4 className="mb-3.5 text-[13px] tracking-[0.05em] text-faint uppercase">{footer.community}</h4>
            <a className={LINK} href={LINKS.playStore} target="_blank" rel="noreferrer">{footer.mobileApp}</a>
            <a className={LINK} href={LINKS.whatsapp} target="_blank" rel="noreferrer">{footer.whatsapp}</a>
            <a className={LINK} href={LINKS.discord} target="_blank" rel="noreferrer">{footer.discord}</a>
            <a className={LINK} href={LINKS.kofi} target="_blank" rel="noreferrer">{footer.donations}</a>
          </div>
        </div>
      </div>

      <div className="page-container flex justify-between border-t border-line py-[22px] text-[13px] text-faint phone:flex-col phone:gap-1.5">
        <span>&copy; {year} {footer.copyright}</span>
        <span>{footer.license}</span>
      </div>
    </footer>
  )
}
