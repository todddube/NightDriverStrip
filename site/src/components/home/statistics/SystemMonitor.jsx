import { useState, useEffect } from 'preact/hooks';

/* ── Helpers ─────────────────────────────────────────────────────────────── */
const fmtBytes = b => {
    if (!b || b <= 0) return '0';
    if (b >= 1048576) return `${(b / 1048576).toFixed(1)} MB`;
    return `${(b / 1024).toFixed(0)} KB`;
};
const clamp = (v, lo = 0, hi = 100) => Math.max(lo, Math.min(hi, v || 0));
const level = (pct, warn, hot) => (pct >= hot ? 'hot' : pct >= warn ? 'warn' : 'ok');

/* ── Append-only history ─────────────────────────────────────────────────── */
const useHistory = (value, maxLen) => {
    const [hist, setHist] = useState(value == null ? [] : [value]);
    useEffect(() => {
        if (value == null) return;
        setHist(h => {
            const next = [...h, value];
            return next.length > maxLen ? next.slice(-maxLen) : next;
        });
    }, [value, maxLen]);
    return hist;
};

/* ── Trend line: one or more series, filled under the first ─────────────── */
// viewBox x is 0..100 and stretches to the width; vector-effect keeps the stroke at 1.5 px.
// With a fixed max (CPU %) the scale is 0..max. Otherwise it follows the data's recent range, so a value that
// barely moves (free heap) shows its small changes as a line mid-chart instead of a full block.
const H = 34;
const Trend = ({ series, max, label }) => {
    const longest = Math.max(...series.map(s => s.data.length));
    if (longest < 2) return <div className="sys-trend sys-trend--empty" aria-hidden="true" />;
    const all = series.flatMap(s => s.data);
    let lo = 0, hi = max;
    if (max == null) {
        const dmin = Math.min(...all), dmax = Math.max(...all);
        const pad = Math.max((dmax - dmin) * 0.25, Math.abs(dmax) * 0.04, 1);
        lo = Math.max(0, dmin - pad); hi = dmax + pad;
    }
    const y = v => (H - 2 - ((Math.min(Math.max(v, lo), hi) - lo) / (hi - lo)) * (H - 4)).toFixed(1);
    const pts = data => data.map((v, i) => `${((i + longest - data.length) / (longest - 1) * 100).toFixed(2)},${y(v)}`);
    return (
        <svg className="sys-trend" viewBox={`0 0 100 ${H}`} preserveAspectRatio="none" role="img" aria-label={label}>
            {[0.5, 1].map(f => <line key={f} x1="0" x2="100" y1={H - 2 - f * (H - 4)} y2={H - 2 - f * (H - 4)} className="sys-trend-grid" />)}
            {series.map((s, i) => {
                const p = pts(s.data);
                return (
                    <g key={s.key} style={{ '--c': s.color }}>
                        {i === 0 && <polygon className="sys-trend-area" points={`${p.join(' ')} 100,${H} ${p[0].split(',')[0]},${H}`} />}
                        <polyline className="sys-trend-line" points={p.join(' ')} />
                    </g>
                );
            })}
        </svg>
    );
};

/* ── CPU ring gauge ──────────────────────────────────────────────────────── */
const R = 26, CIRC = 2 * Math.PI * R;
const Ring = ({ pct, name, role }) => {
    const lv = level(pct, 60, 85);
    return (
        <div className={`sys-ring sys-ring--${lv}`}>
            <svg viewBox="0 0 64 64" aria-hidden="true">
                <circle className="sys-ring-track" cx="32" cy="32" r={R} />
                <circle className="sys-ring-value" cx="32" cy="32" r={R}
                        style={{ strokeDasharray: CIRC, strokeDashoffset: CIRC * (1 - clamp(pct) / 100) }} />
                <circle className="sys-ring-ticks" cx="32" cy="32" r={R} />
            </svg>
            <div className="sys-ring-center">
                <span className="sys-ring-pct">{Math.round(pct)}<small>%</small></span>
            </div>
            <div className="sys-ring-caption">
                <span className="sys-ring-name">{name}</span>
                <span className="sys-ring-role">{role}</span>
            </div>
        </div>
    );
};

/* ── Memory pool drawn as RAM cells ──────────────────────────────────────── */
const CELLS = 24;
// warn/hot: heap is what runs out in practice. DMA and PSRAM are mostly reserved at boot (display buffers),
// so high usage there is normal and only very high values are flagged.
const Cells = ({ name, used, total, min, warn = 92, hot = 97 }) => {
    if (!total) return null;
    const pct = (used / total) * 100;
    const lit = Math.round((pct / 100) * CELLS);
    const peak = min != null ? Math.round(((total - min) / total) * CELLS) : null;   // high-water mark
    const lv = level(pct, warn, hot);
    return (
        <div className={`sys-mem sys-mem--${lv}`}>
            <div className="sys-mem-head">
                <span className="sys-mem-name">{name}</span>
                <span className="sys-mem-val">{fmtBytes(used)} <span className="text-dim">of {fmtBytes(total)}</span></span>
            </div>
            <div className="sys-cells" role="meter" aria-label={`${name} used`} aria-valuemin={0} aria-valuemax={100} aria-valuenow={Math.round(pct)}>
                {Array.from({ length: CELLS }, (_, i) => (
                    <i key={i} className={i < lit ? 'on' : i === peak - 1 ? 'peak' : ''} style={{ '--i': i }} />
                ))}
            </div>
        </div>
    );
};

/* ── LED frame-rate heartbeat ────────────────────────────────────────────── */
// A chaser of LEDs whose speed follows the real frame rate: one step per ~4 frames.
const Heartbeat = ({ fps }) => (
    <div className="sys-beat" style={{ '--beat': `${fps > 0 ? Math.min(2.4, 32 / fps) : 0}s` }} aria-hidden="true">
        {Array.from({ length: 8 }, (_, i) => <i key={i} style={{ '--i': i }} />)}
    </div>
);

/* ── SystemMonitor ───────────────────────────────────────────────────────── */
// Hooks below must run on every render, so the "no data yet" guard lives in the wrapper.
const SystemMonitorBody = ({ raw, heapSize, dmaSize, psRamSize, maxSamples }) => {
    const c0  = raw.CPU_USED_CORE0 ?? 0;
    const c1  = raw.CPU_USED_CORE1 ?? 0;
    const fps = raw.LED_FPS ?? 0;
    const heapUsed = heapSize  > 0 ? heapSize  - (raw.HEAP_FREE  ?? heapSize)  : 0;
    const dmaUsed  = dmaSize   > 0 ? dmaSize   - (raw.DMA_FREE   ?? dmaSize)   : 0;
    const psrUsed  = psRamSize > 0 ? psRamSize - (raw.PSRAM_FREE ?? psRamSize) : 0;

    const histC0   = useHistory(c0, maxSamples);
    const histC1   = useHistory(c1, maxSamples);
    const histHeap = useHistory(raw.HEAP_FREE ?? null, maxSamples);
    const histFps  = useHistory(fps, maxSamples);

    return (
        <section className="sys" aria-label="System">
            <div className="sys-panel">
                <h3 className="sys-title">Processor</h3>
                <div className="sys-rings">
                    <Ring pct={c0} name="Core 0" role="audio & Wi-Fi" />
                    <Ring pct={c1} name="Core 1" role="drawing" />
                </div>
                <Trend label="CPU load history" max={100} series={[
                    { key: 'c1', data: histC1, color: 'var(--sys-c1)' },
                    { key: 'c0', data: histC0, color: 'var(--sys-c0)' },
                ]} />
                <div className="sys-legend"><i style={{ '--c': 'var(--sys-c0)' }} />Core 0 <i style={{ '--c': 'var(--sys-c1)' }} />Core 1</div>
            </div>

            <div className="sys-panel">
                <h3 className="sys-title">Memory</h3>
                <Cells name="Heap"  used={heapUsed} total={heapSize}  min={raw.HEAP_MIN} warn={70} hot={85} />
                <Cells name="DMA"   used={dmaUsed}  total={dmaSize} />
                <Cells name="PSRAM" used={psrUsed}  total={psRamSize} min={raw.PSRAM_MIN} />
                <Trend label="Free heap history" series={[{ key: 'heap', data: histHeap, color: 'var(--sys-mem)' }]} />
                <div className="sys-legend"><i style={{ '--c': 'var(--sys-mem)' }} />Free heap {fmtBytes(raw.HEAP_FREE)}, lowest {fmtBytes(raw.HEAP_MIN)}</div>
            </div>

            <div className="sys-panel">
                <h3 className="sys-title">Frame rate</h3>
                <div className="sys-fps">
                    <span className="sys-fps-num">{fps}</span>
                    <span className="sys-fps-unit">frames per second</span>
                </div>
                <Heartbeat fps={fps} />
                <Trend label="LED frame rate history" series={[{ key: 'fps', data: histFps, color: 'var(--sys-fps)' }]} />
                <div className="sys-legend">Audio {raw.AUDIO_FPS ?? 0} fps{raw.SERIAL_FPS ? `, serial ${raw.SERIAL_FPS} fps` : ''}</div>
            </div>
        </section>
    );
};

const SystemMonitor = props => (props.raw ? <SystemMonitorBody {...props} /> : null);

export default SystemMonitor;
