import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import morseTree from '../assets/morse-tree.png';
import { CheatSheet } from '../components/CheatSheet';
import { KeyGrid } from '../components/KeyGrid';
import { Glyphs } from '../components/Glyphs';
import { bindLabel, keyLabelById, MOD_SYMBOLS, NAV_ARROWS } from '../components/labels';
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
  MOD_BITS,
  modeById,
  NAV_CODES,
  outputTokens,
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

/**
 * keys: the keyboard plays the layout's keys (U I O / J K L). text: what the keyboard
 * types goes straight to the output, for a Morse keyboard that does its own decoding.
 */
type InputMode = 'keys' | 'text';
const MODE_KEY = 'capture-mode';
const ARROW_KEYS: Record<string, keyof typeof NAV_CODES> = { ArrowLeft: 'left', ArrowRight: 'right', ArrowUp: 'up', ArrowDown: 'down' };
const modSymbols = (bits: number) =>
  (Object.keys(MOD_BITS) as (keyof typeof MOD_BITS)[])
    .filter((m) => bits & MOD_BITS[m])
    .map((m) => MOD_SYMBOLS[m])
    .join('');
const savedMode = (): InputMode => (localStorage.getItem(MODE_KEY) === 'text' ? 'text' : 'keys');

export function Playground({ layout, effort = DEFAULT_EFFORT }: { layout: LayoutConfig; effort?: EffortModel }) {
  const [sim, setSim] = useState<Sim>(freshSim);
  const [focused, setFocused] = useState(false);
  const [mode, setModeState] = useState<InputMode>(savedMode);
  const panel = useRef<HTMLDivElement>(null);
  // A real text field takes the key events: iOS Safari only sends hardware keyboard
  // events to an editable element, and typing into it never scrolls the page.
  const input = useRef<HTMLTextAreaElement>(null);
  const focusInput = () => input.current?.focus({ preventScroll: true });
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

  useEffect(() => input.current?.focus({ preventScroll: true }), []);

  const setMode = (m: InputMode) => {
    localStorage.setItem(MODE_KEY, m);
    setModeState(m);
    releaseAll();
    focusInput();
  };

  const type = (out: string) => setSim((s) => ({ ...s, text: applyOutput(s.text, out) }));

  // Timeout: restarted by every event, fires only while something is pending and no key is held.
  const timeoutMs = layout.timeoutMs ?? 0;
  const armed = canExpire(layout, sim.state);
  useEffect(() => {
    if (!armed) return;
    const timer = setTimeout(() => dispatch({ wait: true }, 'timer'), timeoutMs);
    return () => clearTimeout(timer);
  }, [sim.n, armed, timeoutMs, dispatch]);

  const onKey = (e: React.KeyboardEvent, down: boolean) => {
    if (mode === 'text' && ARROW_KEYS[e.key]) {
      // Arrows from a Morse keyboard's arrows mode, modifiers and all.
    } else if (e.metaKey || e.ctrlKey) return;
    if (mode === 'text') {
      if (!down) return;
      const arrow = ARROW_KEYS[e.key];
      const mods = (e.shiftKey ? MOD_BITS.shift : 0) | (e.metaKey ? MOD_BITS.cmd : 0) | (e.altKey ? MOD_BITS.alt : 0);
      const out = arrow
        ? (mods ? String.fromCharCode(0x10 | mods) : '') + NAV_CODES[arrow]
        : e.key === 'Backspace'
          ? BACKSPACE
          : e.key === 'Enter'
            ? '\n'
            : e.key.length === 1
              ? e.key.toUpperCase()
              : '';
      if (!out) return;
      e.preventDefault();
      type(out);
      return;
    }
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
        <p className="description"><Glyphs text={layout.description} /></p>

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
          onClick={(e) => {
            if (!(e.target as HTMLElement).closest('button')) focusInput();
          }}
        >
          <textarea
            ref={input}
            className="capture-input"
            aria-label="Keyboard input"
            inputMode="none"
            autoCapitalize="off"
            autoCorrect="off"
            autoComplete="off"
            spellCheck={false}
            rows={1}
            value=""
            onChange={(e) => {
              // Anything the key handler didn't take (an IME, an unidentified key) lands here.
              if (mode === 'text' && e.target.value) type(e.target.value.toUpperCase());
            }}
          />
          <div className="capture-hint">
            {focused ? (
              <>
                <span className="live-dot" /> Keyboard live:{' '}
                {mode === 'keys' ? <kbd>{binds}</kbd> : 'typing to the output'}
              </>
            ) : mode === 'keys' ? (
              'Tap here to play the keys from your keyboard'
            ) : (
              'Tap here to type with a Morse keyboard'
            )}
            <span className="muted latch-hint">alt-click a key to latch it</span>
          </div>

          <div className="card-head output-head">
            <h3>Output</h3>
            <span className="mode-switch" role="group" aria-label="Keyboard input">
              <button className={mode === 'keys' ? 'on' : ''} onClick={() => setMode('keys')} title="The keyboard plays the layout's keys">
                Keys
              </button>
              <button className={mode === 'text' ? 'on' : ''} onClick={() => setMode('text')} title="What the keyboard types goes to the output">
                Text
              </button>
            </span>
            <button
              onClick={() => {
                setSim((s) => ({ ...s, text: '' }));
                focusInput();
              }}
            >
              Clear text
            </button>
          </div>
          <div className="output">
            {outputTokens(sim.text).map((t, i) =>
              'key' in t ? (
                <span key={i} className="out-key" title={`${t.key} key`}>
                  {modSymbols(t.mods)}
                  {NAV_ARROWS[t.key]}
                </span>
              ) : t.ch === UNKNOWN ? (
                <span key={i} className="unknown" title="not a Morse character">
                  _
                </span>
              ) : (
                <span key={i}>{t.ch}</span>
              ),
            )}
            <span className="pending">{pretty(sim.state.buffer)}</span>
            <span className="caret" />
          </div>
          <div className="status">
            <span>
              layer <b className={layer !== 'base' ? 'hl' : ''}>{layer}</b>
            </span>
            {layout.modes && (
              <span>
                mode <b className={sim.state.mode ? 'hl' : ''}>{modeById(layout, sim.state.mode)?.name ?? '–'}</b>
              </span>
            )}
            <span>
              buffer <b>{pretty(sim.state.buffer) || '∅'}</b>
            </span>
            <span>
              stroke <b>{sim.state.strokes}</b>
              {layout.strokesPerLetter > 0 && ` / ${layout.strokesPerLetter}`}
            </span>
            <span>
              held <b><Glyphs text={sim.state.held.map((id) => keyLabelById(layout, id)).join(' ') || '–'} /></b>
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
                        <b><Glyphs text={key ? keyLabelById(layout, key.id) : ev.key} /></b>{' '}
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
