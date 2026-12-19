function FloatingIsland({ strings }) {
  return (
    <div className="fixed right-5 bottom-5 z-20 grid size-12 place-items-center rounded-full border border-line-strong bg-white shadow-[0_10px_24px_-6px_rgba(15,23,42,0.16)] transition duration-200 hover:-translate-y-0.5 hover:border-blue hover:shadow-[0_14px_28px_-6px_rgba(26,86,219,0.22)]">
      <a href="#home" className="text-[1.25rem] font-bold text-blue no-underline" aria-label={strings.floating.home}>
        ↑
      </a>
    </div>
  )
}

export default FloatingIsland
