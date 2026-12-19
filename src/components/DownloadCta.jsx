import OsDownloadCta from './OsDownloadCta'

export default function DownloadCta({ strings }) {
  const { downloadCta } = strings

  return (
    <section className="section">
      <div className="page-container">
        <div className="relative flex flex-col items-center gap-4 overflow-hidden rounded-lg border border-line-strong bg-bg px-6 pt-[88px] pb-[72px] text-center">
          <h2 className="text-[clamp(26px,3.2vw,34px)] font-extrabold tracking-[-0.02em]">{downloadCta.heading}</h2>
          <p className="mb-2 text-base text-dim">{downloadCta.text}</p>
          <OsDownloadCta variant="buttons" />
        </div>
      </div>
    </section>
  )
}
