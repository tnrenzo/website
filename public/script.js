function isLightMode() {
  const raw = getComputedStyle(document.documentElement).colorScheme.trim();
  const tokens = raw.split(/\s+/).filter(Boolean);

  if (tokens.includes('light') && !tokens.includes('dark')) return true;
  if (tokens.includes('dark') && !tokens.includes('light')) return false;
  // neither: fall back to just looking at the page color
  return getComputedStyle(document.documentElement).backgroundColor === 'rgb(255, 255, 255)';
}

function applyBackground() {
  Module._set_background(isLightMode())
}

(() => {
    const elements = [...document.querySelectorAll('.scramble > *')]
    const header = document.querySelector('.header-info')
    const gap = 12

    const fits = (r, placed) => placed.every(o =>
        r.right + gap <= o.left || r.left >= o.right + gap ||
        r.bottom + gap <= o.top || r.top >= o.bottom + gap)

    function shuffle(a) { // fair shuffle, unlike sort(() => Math.random() - 0.5)
        for (let i = a.length - 1; i > 0; i--) {
            const j = Math.floor(Math.random() * (i + 1));
            [a[i], a[j]] = [a[j], a[i]]
        }
        return a
    }

    function scramble() {
        document.documentElement.classList.remove('stacked') // measure in absolute mode
        const minTop = header.getBoundingClientRect().bottom + gap
        const placed = []
        const sorted = [...elements].sort((a, b) =>
            b.offsetWidth * b.offsetHeight - a.offsetWidth * a.offsetHeight)

        for (const el of sorted) {
            const w = el.offsetWidth, h = el.offsetHeight
            const spots = []
            for (let y = minTop; y + h <= innerHeight; y += gap)
                for (let x = 0; x + w <= innerWidth; x += gap)
                    spots.push([x, y])

            const spot = shuffle(spots).find(([x, y]) =>
                fits({ left: x, top: y, right: x + w, bottom: y + h }, placed))

            if (!spot) { // doesn't fit: give up and stack normally
                document.documentElement.classList.add('stacked')
                return
            }
            const [x, y] = spot
            el.style.left = x + 'px'
            el.style.top = y + 'px'
            placed.push({ left: x, top: y, right: x + w, bottom: y + h })
        }
    }

    const planetDots = [...document.querySelectorAll('.planet-dot')]

    function selectPlanet(id) {
        planetDots.forEach((dot, i) => dot.classList.toggle('active', i === id))
        window.Module?._set_planet?.(id)
    }

    planetDots.forEach((dot, id) => {
        dot.addEventListener('click', () => selectPlanet(id))
    })

    let pending
    window.addEventListener('resize', () => {
        cancelAnimationFrame(pending)
        pending = requestAnimationFrame(scramble)
    })
    document.querySelector('.scramble video')
        ?.addEventListener('loadedmetadata', scramble) // in case it has no width/height attrs
    document.fonts?.ready.then(scramble)
    scramble()

    // only check background after emscripten did it's thing
    Module.onRuntimeInitialized = () => {
        applyBackground()
        matchMedia('(prefers-color-schema: dark)')
          .addEventListener('change', applyBackground)
    }
})();
