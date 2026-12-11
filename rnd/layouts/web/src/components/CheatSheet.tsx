import { useMemo } from 'react';
import { bestGesture, tapGestures } from '../engine/analyze';
import { complexity, scoreColor } from '../engine/complexity';
import type { EffortModel } from '../engine/effort';
import { actionFor, activeLayer, commitBranch, feed, initialState, isWait, keyById } from '../engine/interpreter';
import { encode, MORSE, pretty } from '../engine/morse';
import type { GestureEvent, LayoutConfig } from '../engine/types';
import { actionLabel } from './labels';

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
  const { perPress, score } = complexity(layout, events);
  let state = initialState();
  let presses = 0;
  for (const ev of events) {
    if (isWait(ev)) {
      out.push({ label: '⏱', joined: false, wait: true, score: presses ? perPress[presses - 1] : 1 });
    } else if (ev.down) {
      const key = keyById(layout, ev.key)!;
      const action = actionFor(key, activeLayer(layout, state));
      const did = action.type === 'commit' ? commitBranch(action, state) : action;
      out.push({
        label: actionLabel(did),
        joined: state.held.length > 0,
        wait: false,
        score: perPress[presses++],
        corner: {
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

export function CheatSheet({ layout, effort }: { layout: LayoutConfig; effort: EffortModel }) {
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
        const look = r.tokens.map((k) => k.label + (k.wait ? '~' : '')).join(' ');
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
                {rows.length ? (
                  rows.map((r, n) => (
                    <span key={n} className="sheet-row">
                      {r.tokens.map((k, i) => (
                        <span
                          key={i}
                          className={`ks${k.joined ? ' joined' : ''}${k.wait ? ' wait' : ''}${
                            k.corner ? ` at-${k.corner.v} at-${k.corner.h}` : ''
                          }`}
                          style={{
                            color: scoreColor(k.score),
                            borderColor: scoreColor(k.score),
                          }}
                        >
                          {bullet(k.label)}
                        </span>
                      ))}
                      <span className="sheet-score" style={{ color: scoreColor(r.score) }}>
                        {Math.round(r.score * 100)}%
                      </span>
                    </span>
                  ))
                ) : (
                  <span className="sheet-code">{bullet(pretty(encode(ch) ?? ''))}</span>
                )}
              </span>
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
      </div>
      {section('Letters', LETTERS)}
      {section('Numbers', DIGITS)}
      {section('Symbols', SYMBOLS)}
    </div>
  );
}
