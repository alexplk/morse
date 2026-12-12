import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import morseTree from '../assets/morse-tree.png';
import { CheatSheet } from '../components/CheatSheet';
import { KeyGrid } from '../components/KeyGrid';
import { bindLabel, keyLabelById } from '../components/labels';
import { DEFAULT_EFFORT, type EffortModel } from '../engine/effort';
import {
  activeLayer,
  applyOutput,
  BACKSPACE,
  canExpire,
  feed,
  initialState,
  isWait,
  keyById,
  keyByBind,
  type State,
  UNKNOWN,
} from '../engine/interpreter';
import { pretty } from '../engine/morse';
import type { GestureEvent, LayoutConfig } from '../engine/types';

interface LogEntry {
  id: number;
  t: number;
  dt: number;
  ev: GestureEvent;
  source: 'keyboard' | 'mouse' | 'timer';
  layerBefore: string;
  notes: string[];
  out: string;
  buffer: string;
  held: string[];
}

interface Sim {
  state: State;
  text: string;
  log: LogEntry[];
  t0: number | null;
  tLast: number;
  n: number;
}

const freshSim = (): Sim => ({ state: initialState(), text: '', log: [], t0: null, tLast: 0, n: 0 });
const MAX_LOG = 500;

export function Playground({ layout, effort = DEFAULT_EFFORT }: { layout: LayoutConfig; effort?: EffortModel }) {
  const [sim, setSim] = useState<Sim>(freshSim);
  const [focused, setFocused] = useState(false);
  const panel = useRef<HTMLDivElement>(null);
  const simRef = useRef(sim);
  simRef.current = sim;

  const dispatch = useCallback(
    (ev: GestureEvent, source: LogEntry['source']) => {
      const now = performance.now();
      setSim((prev) => {
        if (isWait(ev) && !canExpire(layout, prev.state)) return prev;
        const r = feed(layout, prev.state, ev);
        const t0 = prev.t0 ?? now;
        const entry: LogEntry = {
          id: prev.n,
          t: now - t0,
          dt: prev.t0 === null ? 0 : now - prev.tLast,
          ev,
          source,
          layerBefore: activeLayer(layout, prev.state),
          notes: r.notes,
          out: r.out,
          buffer: r.state.buffer,
          held: r.state.held,
        };
        return {
          state: r.state,
          text: applyOutput(prev.text, r.out),
          log: [entry, ...prev.log].slice(0, MAX_LOG),
          t0,
          tLast: now,
          n: prev.n + 1,
        };
      });
    },
    [layout],
  );

  const releaseAll = useCallback(() => {
    for (const id of simRef.current.state.held) dispatch({ key: id, down: false }, 'keyboard');
  }, [dispatch]);

  useEffect(() => panel.current?.focus(), []);

  // Timeout: restarted by every event, fires only while something is pending and no key is held.
  const timeoutMs = layout.timeoutMs ?? 0;
  const armed = canExpire(layout, sim.state);
  useEffect(() => {
    if (!armed) return;
    const timer = setTimeout(() => dispatch({ wait: true }, 'timer'), timeoutMs);
    return () => clearTimeout(timer);
  }, [sim.n, armed, timeoutMs, dispatch]);

  const onKey = (e: React.KeyboardEvent, down: boolean) => {
    if (e.metaKey || e.ctrlKey) return;
    const key = keyByBind(layout, e.code);
    if (!key) return;
    e.preventDefault();
    if (e.repeat) return;
    dispatch({ key: key.id, down }, 'keyboard');
  };

  const pressed = useMemo(() => new Set(sim.state.held), [sim.state.held]);
  const layer = activeLayer(layout, sim.state);
  const binds = layout.keys.map((k) => bindLabel(k.bind)).join(' ');

  return (
    <div className="playground">
      <section className="pg-left">
        <p className="description">{layout.description}</p>

        <div className="card tree-card">
          <div className="card-head">
            <h3>Morse tree</h3>
          </div>
          <img className="morse-tree" src={morseTree} alt="Morse code tree: dots and dashes from the start node to each letter" />
        </div>

        <CheatSheet layout={layout} effort={effort} />
      </section>

      <section className="pg-right">
        <div
          ref={panel}
          tabIndex={0}
          className={`capture${focused ? ' focused' : ''}`}
          onKeyDown={(e) => onKey(e, true)}
          onKeyUp={(e) => onKey(e, false)}
          onFocus={() => setFocused(true)}
          onBlur={(e) => {
            // Focus moving to a button inside the panel keeps it live.
            if (panel.current?.contains(e.relatedTarget as Node | null)) return;
            setFocused(false);
            releaseAll();
          }}
          onPointerDown={(e) => {
            if (!(e.target as HTMLElement).closest('button')) panel.current?.focus();
          }}
        >
          <div className="capture-hint">
            {focused ? (
              <>
                <span className="live-dot" /> Keyboard live: <kbd>{binds}</kbd>
              </>
            ) : (
              'Click here to play the keys from your keyboard'
            )}
            <span className="muted"> · alt-click a key to latch it</span>
          </div>

          <div className="card-head output-head">
            <h3>Output</h3>
            <button
              onClick={() => {
                setSim((s) => ({ ...s, text: '' }));
                panel.current?.focus();
              }}
            >
              Clear text
            </button>
          </div>
          <div className="output">
            {sim.text.split(UNKNOWN).map((part, i) => (
              <span key={i}>
                {i > 0 && <span className="unknown" title="not a Morse character">_</span>}
                {part}
              </span>
            ))}
            <span className="pending">{pretty(sim.state.buffer)}</span>
            <span className="caret" />
          </div>
          <div className="status">
            <span>
              layer <b className={layer !== 'base' ? 'hl' : ''}>{layer}</b>
            </span>
            <span>
              buffer <b>{pretty(sim.state.buffer) || '∅'}</b>
            </span>
            <span>
              stroke <b>{sim.state.strokes}</b>
              {layout.strokesPerLetter > 0 && ` / ${layout.strokesPerLetter}`}
            </span>
            <span>
              held <b>{sim.state.held.map((id) => keyLabelById(layout, id)).join(' ') || '–'}</b>
            </span>
            <span>
              timeout <b>{timeoutMs > 0 ? `${timeoutMs} ms → ${layout.timeoutAction ?? 'commit'}` : 'off'}</b>
            </span>
          </div>

          <KeyGrid
            layout={layout}
            pressed={pressed}
            state={sim.state}
            onDown={(id) => dispatch({ key: id, down: true }, 'mouse')}
            onUp={(id) => dispatch({ key: id, down: false }, 'mouse')}
          />
        </div>

        <div className="card log-card">
          <div className="card-head">
            <h3>Events</h3>
            <button onClick={() => setSim(freshSim())}>Reset</button>
          </div>
          <div className="log">
            <table>
              <thead>
                <tr>
                  <th>t ms</th>
                  <th>Δ ms</th>
                  <th />
                  <th>key</th>
                  <th>interpretation</th>
                  <th>buffer</th>
                  <th>out</th>
                </tr>
              </thead>
              <tbody>
                {sim.log.map((e) => {
                  const ev = e.ev;
                  if (isWait(ev)) {
                    return (
                      <tr key={e.id} className="ev-timeout">
                        <td className="num">{e.t.toFixed(0)}</td>
                        <td className="num">{e.dt.toFixed(0)}</td>
                        <td className="arrow">⏱</td>
                        <td>
                          <b>timeout</b>
                        </td>
                        <td>{e.notes.join(' · ')}</td>
                        <td className="mono">{pretty(e.buffer)}</td>
                        <td className="out">{e.out.replace(/ /g, '␣')}</td>
                      </tr>
                    );
                  }
                  const key = keyById(layout, ev.key);
                  return (
                    <tr key={e.id} className={ev.down ? 'ev-down' : 'ev-up'}>
                      <td className="num">{e.t.toFixed(0)}</td>
                      <td className="num">{e.dt.toFixed(0)}</td>
                      <td className="arrow">{ev.down ? '↓' : '↑'}</td>
                      <td>
                        <b>{key ? keyLabelById(layout, key.id) : ev.key}</b>{' '}
                        <span className="muted">
                          {key ? `R${key.row}C${key.col}` : ''} {e.source === 'mouse' ? '🖱' : ''}
                        </span>
                      </td>
                      <td>{e.notes.join(' · ')}</td>
                      <td className="mono">{pretty(e.buffer)}</td>
                      <td className="out">{e.out.replace(/ /g, '␣').replace(new RegExp(BACKSPACE, 'g'), '⌫')}</td>
                    </tr>
                  );
                })}
                {sim.log.length === 0 && (
                  <tr>
                    <td colSpan={7} className="muted empty">
                      Press keys to see down/up events and how this layout reads them.
                    </td>
                  </tr>
                )}
              </tbody>
            </table>
          </div>
        </div>
      </section>
    </div>
  );
}
