import { useMemo, useState } from 'react';
import { bestGesture, tapGestures } from '../engine/analyze';
import { complexity, scoreColor } from '../engine/complexity';
import type { EffortModel } from '../engine/effort';
import { actionFor, activeLayer, commitBranch, feed, initialState, isWait, keyById } from '../engine/interpreter';
import { encode, MORSE, pretty } from '../engine/morse';
import type { GestureEvent, LayoutConfig } from '../engine/types';
import { Glyphs } from './Glyphs';
import { actionLabel, modeKeyLabel, shortName } from './labels';

const LETTERS = MORSE.map(([, c]) => c).filter((c) => /[A-Z]/.test(c));
const DIGITS = MORSE.map(([, c]) => c).filter((c) => /[0-9]/.test(c));
const SYMBOLS = [' ', ...MORSE.map(([, c]) => c).filter((c) => !/[A-Z0-9]/.test(c))];

/**
 * Up to three tap-only gestures within MAX_PRESSES, simplest first (complexity
 * score, then effort). Holds only when there is no tap-only way.
 */
const MAX_PRESSES = 6;
const MAX_SHOWN = 3;
const ANY = { optimize: 'strokes' as const, maxPresses: MAX_PRESSES };

interface Token {
  label: string;
  /** Pressed while the previous key of the gesture is still down (a roll or chord). */
  joined: boolean;
  wait: boolean;
  /** Complexity score once this press is counted. */
  score: number;
  /** Rolls into the press before it (an easy roll): drawn in the same pill. */
  rolled: boolean;
  /** Where the key sits (1-based), for the roll chart. */
  pos?: { row: number; col: number; commit: boolean };
  /** Corner marking where the key sits (e.g. "top left"). */
  corner?: { v: 'top' | 'bottom'; h: 'left' | 'mid' | 'right' };
}

interface Row {
  tokens: Token[];
  score: number;
}

/**
 * One square per press, labelled with what that press did: the action in the
 * layer active at the time (so shifted pairs read ··), and ⇧ for commit pressed
 * first. Read left to right, the elements spell the Morse code.
 */
function row(layout: LayoutConfig, events: GestureEvent[]): Row {
  const out: Token[] = [];
  const { perPress, rolled, score } = complexity(layout, events);
  let state = initialState();
  let presses = 0;
  for (const ev of events) {
    if (isWait(ev)) {
      out.push({ label: '⏱', joined: false, wait: true, score: presses ? perPress[presses - 1] : 1, rolled: false });
    } else if (ev.down) {
      const key = keyById(layout, ev.key)!;
      const action = actionFor(key, activeLayer(layout, state));
      const did = action.type === 'commit' ? commitBranch(action, state) : action;
      out.push({
        label: actionLabel(did),
        joined: state.held.length > 0,
        wait: false,
        score: perPress[presses],
        rolled: rolled[presses++],
        pos: { row: key.row, col: key.col, commit: key.layers.base.type === 'commit' },
        // The commit chevrons name their own key, and a marker would run into them.
        corner:
          did.type === 'commit'
            ? undefined
            : {
                v: key.row === layout.rows && layout.rows > 1 ? 'bottom' : 'top',
                h: key.col === 1 ? 'left' : key.col === layout.cols ? 'right' : 'mid',
              },
      });
    }
    state = feed(layout, state, ev, false).state;
  }
  return { tokens: out, score };
}

const bullet = (text: string) => text.replace(/·/g, '•');

/**
 * Tokens split into what is drawn: an easy roll that takes in a commit key shares one
 * pill. A gap roll (two outer keys, no commit) costs nothing in the score but is drawn
 * as separate keys, since it skips the middle column.
 */
function strokes(tokens: Token[]): Token[][] {
  const groups: Token[][] = [];
  for (const t of tokens) {
    if (t.rolled && groups.length) groups[groups.length - 1].push(t);
    else groups.push([t]);
  }
  return groups.flatMap((g) => (g.some((t) => t.pos?.commit) ? [g] : g.map((t) => [t])));
}

/**
 * How a roll is drawn. keys: its squares side by side in one pill. chart: one wide
 * square holding a picture of the keypad with the roll's path drawn through it.
 */
type RollView = 'keys' | 'chart';
const ROLL_VIEW_KEY = 'sheet-rolls';
const savedRollView = (): RollView => (localStorage.getItem(ROLL_VIEW_KEY) === 'chart' ? 'chart' : 'keys');

/**
 * The keys of a roll in the order the hand moves. A commit rolled in can go before or
 * after the last symbol, so with two symbols the path sweeps across the columns
 * from the first to the second (–· · ︽ is drawn C3 → ︽ → C1).
 */
function rollPath(group: Token[]): { row: number; col: number }[] {
  const keys = group.flatMap((t) => (t.pos ? [t.pos] : []));
  const symbols = keys.filter((k) => !k.commit);
  if (symbols.length < 2 || symbols[0].col === symbols[1].col) return keys;
  const dir = Math.sign(symbols[1].col - symbols[0].col);
  return [...keys].sort((a, b) => dir * (a.col - b.col));
}

const CELL = 10;

function RollChart({ group, layout }: { group: Token[]; layout: LayoutConfig }) {
  const last = group[group.length - 1];
  const color = scoreColor(last.score);
  const pts = rollPath(group).map((k) => [(k.col - 0.5) * CELL, (k.row - 0.5) * CELL]);
  const w = layout.cols * CELL;
  const h = layout.rows * CELL;
  const [sx, sy] = pts[0];
  const [ex, ey] = pts[pts.length - 1];
  const [px, py] = pts[pts.length - 2];
  // Arrow head: its tip on the last key's centre, pointing along the last segment.
  const len = Math.hypot(ex - px, ey - py) || 1;
  const [ux, uy] = [(ex - px) / len, (ey - py) / len];
  const head = 3.4;
  const tip = `${ex},${ey} ${ex - ux * head - uy * head * 0.7},${ey - uy * head + ux * head * 0.7} ${
    ex - ux * head + uy * head * 0.7
  },${ey - uy * head - ux * head * 0.7}`;
  const title = group.map((t) => t.label).join(' → ');
  return (
    <span
      className="ks ks-chart"
      title={`roll: ${title}`}
      style={{ color, borderColor: color, aspectRatio: `${layout.cols} / ${layout.rows}` }}
    >
      <svg viewBox={`0 0 ${w} ${h}`} aria-label={`roll: ${title}`}>
        {Array.from({ length: layout.rows * layout.cols }, (_, i) => (
          <rect
            key={i}
            className="ks-chart-cell"
            x={(i % layout.cols) * CELL + 1}
            y={Math.floor(i / layout.cols) * CELL + 1}
            width={CELL - 2}
            height={CELL - 2}
            rx={1.5}
          />
        ))}
        <polyline
          points={pts.map((p) => p.join(',')).join(' ')}
          fill="none"
          stroke="currentColor"
          strokeWidth={1.6}
          strokeLinejoin="miter"
          strokeLinecap="round"
        />
        <circle cx={sx} cy={sy} r={1.9} fill="currentColor" />
        <polygon points={tip} fill="currentColor" />
      </svg>
    </span>
  );
}

function Square({ k }: { k: Token }) {
  return (
    <span
      className={`ks${k.joined ? ' joined' : ''}${k.wait ? ' wait' : ''}${k.corner ? ` at-${k.corner.v} at-${k.corner.h}` : ''}`}
      style={{ color: scoreColor(k.score), borderColor: scoreColor(k.score) }}
    >
      <Glyphs text={bullet(k.label)} />
    </span>
  );
}

export function CheatSheet({ layout, effort }: { layout: LayoutConfig; effort: EffortModel }) {
  const [rollView, setRollViewState] = useState<RollView>(savedRollView);
  const setRollView = (v: RollView) => {
    localStorage.setItem(ROLL_VIEW_KEY, v);
    setRollViewState(v);
  };
  const gestures = useMemo(() => {
    const m = new Map<string, Row[]>();
    for (const ch of [...LETTERS, ...DIGITS, ...SYMBOLS]) {
      const shown = new Map<string, Row>();
      // Plans come in effort order; a stable sort by score keeps effort as the tie-break.
      // Different keys can show the same squares (⇧ · and ⇧ ·– both read ⇧ ··); list each look once.
      const rows = tapGestures(layout, effort, ch, MAX_PRESSES)
        .map((plan) => row(layout, plan.events))
        .sort((a, b) => b.score - a.score);
      for (const r of rows) {
        const look = r.tokens.map((k) => (k.rolled ? '|' : ' ') + k.label + (k.wait ? '~' : '')).join('');
        if (!shown.has(look)) shown.set(look, r);
        if (shown.size === MAX_SHOWN) break;
      }
      if (shown.size === 0) {
        const plan = bestGesture(layout, effort, ch, ANY);
        if (plan) shown.set('', row(layout, plan.events));
      }
      m.set(ch, [...shown.values()]);
    }
    return m;
  }, [layout, effort]);

  const section = (title: string, chars: string[]) => (
    <>
      <h4>{title}</h4>
      <div className="sheet">
        {chars.map((ch) => {
          const rows = gestures.get(ch) ?? [];
          return (
            <div key={ch} className={`sheet-cell${rows.length ? '' : ' none'}`}>
              <span className="sheet-ch">{ch === ' ' ? '␣' : ch}</span>
              <span className="sheet-keys">
                {rows.map((r, n) => (
                  <span key={n} className="sheet-row">
                    {strokes(r.tokens).map((group, i) =>
                      group.length === 1 ? (
                        <Square key={i} k={group[0]} />
                      ) : rollView === 'chart' ? (
                        <RollChart key={i} group={group} layout={layout} />
                      ) : (
                        <span key={i} className="ks-roll" title="one motion: an easy roll">
                          {group.map((k, j) => (
                            <Square key={j} k={k} />
                          ))}
                        </span>
                      ),
                    )}
                    <span className="sheet-score" style={{ color: scoreColor(r.score) }}>
                      {Math.round(r.score * 100)}%
                    </span>
                  </span>
                ))}
              </span>
              <span className="sheet-code">{bullet(pretty(encode(ch) ?? ''))}</span>
            </div>
          );
        })}
      </div>
    </>
  );

  return (
    <div className="card">
      <div className="card-head">
        <h3>Cheat sheet</h3>
        <span className="mode-switch" role="group" aria-label="How rolls are shown">
          <button className={rollView === 'keys' ? 'on' : ''} onClick={() => setRollView('keys')} title="A roll's keys side by side in one pill">
            Roll keys
          </button>
          <button className={rollView === 'chart' ? 'on' : ''} onClick={() => setRollView('chart')} title="A roll as one key with its path drawn on the keypad">
            Roll chart
          </button>
        </span>
      </div>
      {section('Letters', LETTERS)}
      {section('Numbers', DIGITS)}
      {section('Symbols', SYMBOLS)}
      {layout.modes && layout.modes.length > 0 && (
        <>
          <h4>Modes</h4>
          <div className="modes">
            {layout.modes.map((m) => (
              <div key={m.id} className="mode-card">
                <div className="mode-name">
                  {m.name} <span className="muted">· {m.until === 'release' ? 'while held' : 'until exit'}</span>
                </div>
                {m.description && (
                  <p className="muted small">
                    <Glyphs text={m.description} />
                  </p>
                )}
                <div className="mode-grid" style={{ gridTemplateColumns: `repeat(${layout.cols}, 1fr)` }}>
                  {[...layout.keys]
                    .sort((a, b) => a.row - b.row || a.col - b.col)
                    .map((k) => {
                      const a = m.keys[k.id];
                      // The keys that start the mode name their own symbol: "1st ⌄", "2nd ·".
                      const own = bullet(actionLabel(k.layers.base));
                      const enter = k.id === m.enter.prefix ? `hold ${own} first` : k.id === m.enter.key ? `then ${own}` : '';
                      return (
                        <span key={k.id} className={`mode-key${enter ? ' enter' : ''}${a || enter ? '' : ' unused'}`}>
                          <b>{a && <Glyphs text={bullet(modeKeyLabel(k, a))} />}</b>
                          {a && <small>{shortName(a)}</small>}
                          {m.whenModified?.[k.id] && (
                            <small className="mode-enter">with modifier: {actionLabel(m.whenModified[k.id])}</small>
                          )}
                          {enter && (
                            <small className="mode-enter">
                              <Glyphs text={enter} />
                            </small>
                          )}
                        </span>
                      );
                    })}
                </div>
              </div>
            ))}
          </div>
        </>
      )}
    </div>
  );
}
