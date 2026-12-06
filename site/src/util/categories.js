export const CATEGORIES = [
    { id: 'fire',     label: 'Fire & Smoke',     hue:  22, keywords: ['fire', 'flame', 'smoke', 'ember', 'torch', 'heat', 'amber', 'inferno', 'lava'] },
    { id: 'weather',  label: 'Weather',           hue: 195, keywords: ['snow', 'rain', 'wind', 'storm', 'twister', 'aurora', 'cloud', 'lightning', 'weather'] },
    { id: 'space',    label: 'Space',             hue: 265, keywords: ['star', 'supernova', 'galaxy', 'nebula', 'nova', 'comet', 'cosmos'] },
    { id: 'audio',    label: 'Audio Reactive',    hue: 330, keywords: ['spectrum', 'audio', 'beat', 'music', 'sound', 'bass', 'analyzer', 'frequency', 'vu '] },
    { id: 'geo',      label: 'Geometric',         hue: 170, keywords: ['radial', 'wave', 'spiral', 'spiro', 'tunnel', 'hypnosis', 'ribbon', 'maze', 'helix', 'vortex', 'ring', 'bounce', 'lattice', 'cube', 'tesseract', 'line', 'circle', 'circuit', 'pinwheel', 'pulsar', 'swirl', 'rose', 'sunburst', 'crystal'] },
    { id: 'particle', label: 'Particles & Flow',  hue: 140, keywords: ['ball', 'particle', 'flow', 'metaball', 'blob', 'drop', 'confetti', 'splash', 'field', 'diffusion', 'walking', 'liquid', 'colorball', 'powder'] },
    { id: 'color',    label: 'Color & Light',     hue:  45, keywords: ['rainbow', 'color', 'gamma', 'noise', 'blur', 'blurring', 'strobe', 'plasma', 'kaleid', 'picasso', 'gradient', 'hue', 'palette', 'fill', 'cycle', 'twinkle', 'fade'] },
    { id: 'classic',  label: 'Retro & Characters', hue:   0, keywords: ['snake', 'life', 'pacman', 'rodent', 'ghost', 'munch', 'tetris', 'pong', 'invader'] },
    { id: 'info',     label: 'Clocks & Info',     hue: 100, keywords: ['clock', 'stock', 'usa', 'text', 'sub']  },
    { id: 'seasonal', label: 'Seasonal',          hue: 300, keywords: ['holiday', 'christmas', 'tannenbaum', 'xmas'] },
    { id: 'other',    label: 'Other',             hue: 215, keywords: [] },
];

// The owner's choice for specific effects, by the name the device reports. Checked before the keywords, which
// remain the fallback for effects not listed here (new ones, user copies with new names). Grouped by what the
// effect draws, not its name: e.g. the *Wave effects are GhostWave/WaveformEffect, which react to audio.
export const EFFECT_CATEGORIES = {
    // Audio reactive although the name doesn't say so
    'GhostWave': 'audio', 'WaveIn': 'audio', 'WaveOut': 'audio', 'PlasmaWave': 'audio',
    'USA': 'audio',         // spectrum analyzer in red, white and blue
    'Stars': 'audio',       // MusicStar: stars spawned on the beat
    // Animated GIFs and characters
    'Bananaman': 'classic', 'Nyancat': 'classic',
    'Atomic': 'geo',        // GIF: an atom's orbits
    'Twister': 'geo',       // barber-pole stripes, not weather
    'Machine': 'particle',  // walking machine
    'Shikon': 'color', 'Serendipity': 'color', 'MRI': 'color',   // noise / smearing color fields
    'PongClock': 'info', 'On Air': 'info',     // On Air: a lit studio sign (GIF)
    'Tannenbaum': 'seasonal',
};

// Split a name into lowercase words: "PongClock" / "Fire_Log" -> ["pong", "clock"] / ["fire", "log"].
const words = name => name.replace(/([a-z])([A-Z])/g, '$1 $2').toLowerCase().split(/[^a-z0-9]+/).filter(Boolean);

// A keyword matches when a word in the name starts with it ("fire" -> "Fireplace"),
// so "ring" matches "Rings" but not "String" or "Spring". First matching category wins.
export function getEffectCategory(name) {
    if (Object.hasOwn(EFFECT_CATEGORIES, name)) return EFFECT_CATEGORIES[name];
    const ws = words(name);
    for (const cat of CATEGORIES) {
        if (cat.id === 'other') continue;
        if (cat.keywords.some(kw => ws.some(w => w.startsWith(kw.trim())))) return cat.id;
    }
    return 'other';
}

export function getCategory(id) {
    return CATEGORIES.find(c => c.id === id) ?? CATEGORIES[CATEGORIES.length - 1];
}
