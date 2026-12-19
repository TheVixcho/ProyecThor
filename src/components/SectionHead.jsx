export default function SectionHead({ heading, lead }) {
  return (
    <div className="mx-auto mb-14 flex max-w-160 flex-col gap-3.5 text-center">
      <h2 className="text-[clamp(28px,3.6vw,40px)] font-bold leading-[1.15] tracking-[-0.02em]">{heading}</h2>
      <p className="text-[17px] leading-[1.6] text-dim">{lead}</p>
    </div>
  )
}
