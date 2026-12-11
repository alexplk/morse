import { useDeferredValue, useMemo, useState } from 'react';
import { KeyGrid } from '../components/KeyGrid';
import { keyLabelById } from '../components/labels';
import { analyzeText, formatGesture, type Analysis, type Optimize } from '../engine/analyze';
import { DEFAULT_EFFORT, type EffortModel } from '../engine/effort';
import type { Finger } from '../engine/types';
import type { useLayouts } from '../layouts/store';
import { usePersisted } from '../persist';
import { SAMPLES } from '../samples';

const FINGERS: Finger[] = ['thumb', 'index', 'middle', 'ring', 'pinky'];

export function AnalyzerTool({ store }: { store: ReturnType<typeof useLayouts> }) {
  const layouts = store.entries.map((e) => e.layout);
  const [sampleId, setSampleId] = usePersisted('analyzer.sample', 'prose');
  const [custom, setCustom] = usePersisted('analyzer.custom', '');
  const [optimize, setOptimize] = usePersisted<Optimize>('analyzer.optimize', 'effort');
  const [maxPresses, setMaxPresses] = usePersisted('analyzer.maxPresses', 6);
  const [storedModel, setModel] = usePersisted<EffortModel>('analyzer.effort', DEFAULT_EFFORT);
  const model = useMemo(() => ({ ...DEFAULT_EFFORT, ...storedModel }), [storedModel]);
  const [excluded, setExcluded] = usePersisted<string[]>('analyzer.excluded', []);
  const [selected, setSelected] = useState<string | null>(null);

  const sample = SAMPLES.find((s) => s.id === sampleId);
  const text = sample ? sample.text : custom;
  const deferredText = useDeferredValue(text);

  const results = useMemo(() => {
    const out: { id: string; a: Analysis | null; ms: number }[] = [];
    for (const l of layouts) {
      if (excluded.includes(l.id)) {
        out.push({ id: l.id, a: null, ms: 0 });
        continue;
      }
      const t = performance.now();
      const a = analyzeText(l, model, deferredText, { optimize, maxPresses });
      out.push({ id: l.id, a, ms: performance.now() - t });
    }
    return out;
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [JSON.stringify(layouts), model, deferredText, optimize, maxPresses, excluded]);

  const ranked = results.filter((r) => r.a).sort((x, y) => x.a!.effortPerChar - y.a!.effortPerChar);
  const bestEffort = ranked[0]?.a?.effortPerChar;
  const focusId = selected && results.some((r) => r.id === selected && r.a) ? selected : ranked[0]?.id;
  const focus = results.find((r) => r.id === focusId)?.a ?? null;
  const focusLayout = layouts.find((l) => l.id === focusId);

  return (
    <>
      <nav className="sidebar sidebar-2">
        <h2>Sample texts</h2>
        {SAMPLES.map((s) => (
          <button key={s.id} className={`nav-item${s.id === sampleId ? ' active' : ''}`} onClick={() => setSampleId(s.id)}>
            <span>{s.name}</span>
            <span className="nav-meta">{s.text.length} chars</span>
          </button>
        ))}
        <button className={`nav-item${!sample ? ' active' : ''}`} onClick={() => setSampleId('custom')}>
          <span>Custom</span>
          <span className="nav-meta">{custom.length} chars</span>
        </button>
      </nav>

      <main className="main">
        <header className="main-head">
          <div>
            <h1>Typing cost</h1>
            <span className="muted">
              Cheapest key sequence per character, searched through the real interpreter, chained across the text.
            </span>
          </div>
        </header>

        <div className="analyzer-top">
          <div className="card">
            <div className="card-head">
              <h3>Text</h3>
              <span className="muted">{sample ? 'editing copies it to Custom' : 'custom'}</span>
            </div>
            <textarea
              className="sample-text"
              value={text}
              onChange={(e) => {
                setCustom(e.target.value);
                setSampleId('custom');
              }}
            />
          </div>

          <div className="card">
            <div className="card-head">
              <h3>Effort model</h3>
              <button onClick={() => setModel(DEFAULT_EFFORT)}>Defaults</button>
            </div>
            <div className="model-grid">
              <label>
                optimize for
                <select value={optimize} onChange={(e) => setOptimize(e.target.value as Optimize)}>
                  <option value="effort">effort</option>
                  <option value="strokes">fewest strokes</option>
                </select>
              </label>
              <Num label="max presses / char" value={maxPresses} step={1} onChange={(v) => setMaxPresses(Math.max(1, Math.min(10, v)))} />
              {FINGERS.map((f) => (
                <Num key={f} label={`${f} press`} value={model.finger[f]} onChange={(v) => setModel({ ...model, finger: { ...model.finger, [f]: v } })} />
              ))}
              {model.row.map((r, i) => (
                <Num key={i} label={`row ${i + 1} extra`} value={r} onChange={(v) => setModel({ ...model, row: model.row.map((x, j) => (j === i ? v : x)) })} />
              ))}
              <Num label="same key again" value={model.sameKey} onChange={(v) => setModel({ ...model, sameKey: v })} />
              <Num label="same finger, other key" value={model.sameFinger} onChange={(v) => setModel({ ...model, sameFinger: v })} />
              <Num label="same finger per step" value={model.sameFingerTravel} onChange={(v) => setModel({ ...model, sameFingerTravel: v })} />
              <Num label="same finger, 2 back (×)" value={model.sameFingerSkip} onChange={(v) => setModel({ ...model, sameFingerSkip: v })} />
              <Num label="finger switch per row" value={model.rowChange} onChange={(v) => setModel({ ...model, rowChange: v })} />
              <Num label="per key held" value={model.hold} onChange={(v) => setModel({ ...model, hold: v })} />
              <Num label="timeout pause" value={model.wait} onChange={(v) => setModel({ ...model, wait: v })} />
            </div>
          </div>
        </div>

        <div className="card">
          <div className="card-head">
            <h3>Layouts</h3>
            <span className="muted">click a row for details · lower is easier</span>
          </div>
          <table className="compare">
            <thead>
              <tr>
                <th />
                <th>layout</th>
                <th className="num">chars</th>
                <th className="num">presses</th>
                <th className="num">presses / char</th>
                <th className="num">pauses</th>
                <th className="num">effort / char</th>
                <th className="num">vs best</th>
                <th className="num">same-finger</th>
                <th>can't type</th>
                <th className="num">ms</th>
              </tr>
            </thead>
            <tbody>
              {layouts.map((l) => {
                const r = results.find((x) => x.id === l.id)!;
                const a = r.a;
                const on = !excluded.includes(l.id);
                return (
                  <tr key={l.id} className={`${l.id === focusId ? 'selected' : ''}${on ? '' : ' off'}`} onClick={() => a && setSelected(l.id)}>
                    <td onClick={(e) => e.stopPropagation()}>
                      <input
                        type="checkbox"
                        checked={on}
                        onChange={() => setExcluded(on ? [...excluded, l.id] : excluded.filter((x) => x !== l.id))}
                      />
                    </td>
                    <td>{l.name}</td>
                    {a ? (
                      <>
                        <td className="num">{a.chars}</td>
                        <td className="num">{a.presses}</td>
                        <td className="num">{a.pressesPerChar.toFixed(2)}</td>
                        <td className="num">{a.waits}</td>
                        <td className="num">
                          <Bar value={a.effortPerChar} max={Math.max(...ranked.map((x) => x.a!.effortPerChar))} />
                        </td>
                        <td className="num">{bestEffort ? `${(((a.effortPerChar / bestEffort) - 1) * 100).toFixed(0)}%` : ''}</td>
                        <td className="num">{a.presses ? `${((100 * a.sameFinger) / a.presses).toFixed(1)}%` : ''}</td>
                        <td className="mono">{[...a.unreachable.keys()].join(' ')}</td>
                        <td className="num muted">{r.ms.toFixed(0)}</td>
                      </>
                    ) : (
                      <td colSpan={9} className="muted">
                        excluded
                      </td>
                    )}
                  </tr>
                );
              })}
            </tbody>
          </table>
        </div>

        {focus && focusLayout && (
          <div className="analyzer-detail">
            <div className="card">
              <div className="card-head">
                <h3>{focusLayout.name}: key load</h3>
              </div>
              <KeyGrid layout={focusLayout} heat={focus.keyPresses} size="small" />
              <h4>Finger load</h4>
              <table className="fingers">
                <tbody>
                  {Object.entries(focus.fingerPresses)
                    .sort((a, b) => b[1] - a[1])
                    .map(([f, n]) => (
                      <tr key={f}>
                        <td>{f}</td>
                        <td className="num">{n}</td>
                        <td className="wide">
                          <Bar value={n} max={focus.presses} label={`${((100 * n) / focus.presses).toFixed(0)}%`} />
                        </td>
                      </tr>
                    ))}
                </tbody>
              </table>
              <p className="muted small">
                Same key repeats: {focus.sameKey} · same finger, other key: {focus.sameFinger}
                {focus.unsupported.size > 0 && (
                  <>
                    {' '}
                    · skipped (no Morse code): <span className="mono">{[...focus.unsupported.keys()].join(' ')}</span>
                  </>
                )}
              </p>
            </div>

            <div className="card">
              <div className="card-head">
                <h3>Per character</h3>
                <span className="muted">sorted by share of total effort</span>
              </div>
              <div className="perchar">
                <table>
                  <thead>
                    <tr>
                      <th>char</th>
                      <th className="num">count</th>
                      <th>gesture (first use)</th>
                      <th className="num">presses</th>
                      <th className="num">pauses</th>
                      <th className="num">effort</th>
                      <th className="num">share</th>
                    </tr>
                  </thead>
                  <tbody>
                    {focus.perChar.map((c) => (
                      <tr key={c.ch}>
                        <td className="sheet-ch">{c.ch === ' ' ? '␣' : c.ch}</td>
                        <td className="num">{c.count}</td>
                        <td className="mono">{formatGesture(c.gesture, (id) => keyLabelById(focusLayout, id))}</td>
                        <td className="num">{(c.presses / c.count).toFixed(1)}</td>
                        <td className="num">{(c.waits / c.count).toFixed(1)}</td>
                        <td className="num">{(c.effort / c.count).toFixed(2)}</td>
                        <td className="num">
                          <Bar value={c.effort} max={focus.perChar[0].effort} label={`${((100 * c.effort) / focus.effort).toFixed(1)}%`} />
                        </td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
            </div>
          </div>
        )}
      </main>
    </>
  );
}

function Num({ label, value, onChange, step = 0.1 }: { label: string; value: number; onChange: (v: number) => void; step?: number }) {
  return (
    <label>
      {label}
      <input type="number" step={step} value={value} onChange={(e) => onChange(Number(e.target.value))} />
    </label>
  );
}

function Bar({ value, max, label }: { value: number; max: number; label?: string }) {
  return (
    <span className="bar">
      <span className="bar-fill" style={{ width: `${max ? (100 * value) / max : 0}%` }} />
      <span className="bar-label">{label ?? value.toFixed(2)}</span>
    </span>
  );
}
