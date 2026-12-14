// Typing-cost analysis. Instead of a separate encoder per layout, it searches
// key-down/up sequences through the real interpreter, so whatever the
// interpreter does (shift, one-shots, auto-commit, chords, rolls) is exactly
// what gets measured.

import { encode } from './morse';
import { BACKSPACE, canExpire, feed, initialState, isIdle, isWait, keyById, type State } from './interpreter';
import { fingerId, historyKey, NO_HISTORY, pressCost, type EffortModel, type History } from './effort';
import type { GestureEvent, KeyDef, LayoutConfig } from './types';

export type Optimize = 'effort' | 'strokes';

export interface SearchOptions {
  optimize: Optimize;
  /** Give up on gestures longer than this many presses. */
  maxPresses: number;
  /** Most keys down at once (1 = taps only, no holds or rolls). Default: 3 for chord layouts, 2 otherwise. */
  maxHeld?: number;
}

export const DEFAULT_SEARCH: SearchOptions = { optimize: 'effort', maxPresses: 6 };

export interface Plan {
  events: GestureEvent[];
  presses: number;
  /** Timeouts waited for. */
  waits: number;
  effort: number;
  /** Search cost (effort, or presses first when optimizing strokes). */
  cost: number;
  /** Last two keys pressed, for the transitions into the next character. */
  end: History;
}

class Heap<T> {
  private items: { p: number; v: T }[] = [];
  get size() {
    return this.items.length;
  }
  push(p: number, v: T) {
    const a = this.items;
    a.push({ p, v });
    let i = a.length - 1;
    while (i > 0) {
      const j = (i - 1) >> 1;
      if (a[j].p <= a[i].p) break;
      [a[i], a[j]] = [a[j], a[i]];
      i = j;
    }
  }
  pop(): T {
    const a = this.items;
    const top = a[0];
    const last = a.pop()!;
    if (a.length > 0) {
      a[0] = last;
      let i = 0;
      for (;;) {
        const l = 2 * i + 1;
        const r = l + 1;
        let m = i;
        if (l < a.length && a[l].p < a[m].p) m = l;
        if (r < a.length && a[r].p < a[m].p) m = r;
        if (m === i) break;
        [a[i], a[m]] = [a[m], a[i]];
        i = m;
      }
    }
    return top.v;
  }
}

interface Node {
  s: State;
  hist: History;
  emitted: string;
  presses: number;
  waits: number;
  effort: number;
  depth: number;
  parent: Node | null;
  ev: GestureEvent | null;
}

const nodeKey = (s: State, hist: History, emitted: string) =>
  `${s.buffer}|${s.strokes}|${s.held.join(',')}|${s.oneShot}|${s.oneShotKey}|${s.oneShotUsed}|${s.letterLayer}|${s.lastLayer}|${s.lastStroke}|${s.firstStroke}|${s.modAlone}|${s.chord.join(',')}|${s.chordLayer}|${s.together}|${s.mode}|${s.prefix}|${s.prefixUsed}|${s.modKey}|${s.modCount}|${historyKey(hist)}|${emitted}`;

const costOf = (opts: SearchOptions, presses: number, effort: number) =>
  opts.optimize === 'strokes' ? presses * 1000 + effort : effort + presses * 1e-3;

function eventsOf(n: Node): GestureEvent[] {
  const out: GestureEvent[] = [];
  for (let p: Node | null = n; p?.ev; p = p.parent) out.push(p.ev);
  return out.reverse();
}

/** Chord-mode prefixes that can still become a defined chord (or a single tap). */
function chordPrefixes(layout: LayoutConfig): Set<string> | null {
  if (layout.resolve !== 'chord') return null;
  const set = new Set<string>();
  for (const c of layout.chords ?? []) {
    const orders = c.ordered ? [c.keys] : permutations(c.keys);
    for (const keys of orders) for (let i = 1; i <= keys.length; i++) set.add(keys.slice(0, i).join(','));
  }
  for (const k of layout.keys) set.add(k.id);
  return set;
}

function permutations<T>(xs: T[]): T[][] {
  if (xs.length <= 1) return [xs];
  return xs.flatMap((x, i) => permutations([...xs.slice(0, i), ...xs.slice(i + 1)]).map((rest) => [x, ...rest]));
}

/**
 * Cheapest gestures that type the single character `target` from an idle
 * interpreter, given the previously pressed keys. Returns the best plan per
 * ending history (see historyKey).
 */
export function searchGestures(
  layout: LayoutConfig,
  model: EffortModel,
  target: string,
  start: History = NO_HISTORY,
  opts: SearchOptions = DEFAULT_SEARCH,
): Map<string, Plan> {
  const found = new Map<string, Plan>();
  // The pending buffer only ever leaves as decode(buffer), so it must stay a
  // prefix of the target's code, and be empty once the target is out.
  const code = target === ' ' ? '' : encode(target);
  if (code === null) return found;
  // An unmapped chord does nothing, so never worth exploring.
  const prefixes = chordPrefixes(layout);
  const maxHeld = opts.maxHeld ?? (layout.resolve === 'chord' ? 3 : 2);
  const usable = layout.keys.filter((k) => Object.values(k.layers).some((a) => a.type !== 'none'));
  // Ending on a different key only changes the next character's first press,
  // so plans costing more than the best one plus that swing are never useful.
  const swing =
    model.sameKey +
    (1 + model.sameFingerSkip) * (model.sameFinger + model.sameFingerTravel * (layout.rows + layout.cols)) +
    model.rowChange * layout.rows;
  let cap = Infinity;

  const best = new Map<string, number>();
  const done = new Set<string>();
  const heap = new Heap<Node>();
  const root: Node = { s: initialState(), hist: start, emitted: '', presses: 0, waits: 0, effort: 0, depth: 0, parent: null, ev: null };
  heap.push(0, root);

  while (heap.size > 0) {
    const n = heap.pop();
    const cost = costOf(opts, n.presses, n.effort);
    if (cost > cap) break;
    const k = nodeKey(n.s, n.hist, n.emitted);
    if (done.has(k)) continue;
    done.add(k);

    if (n.presses > 0 && n.emitted === target && isIdle(n.s)) {
      if (found.size === 0) cap = cost + swing;
      const hk = historyKey(n.hist);
      if (!found.has(hk)) {
        found.set(hk, { events: eventsOf(n), presses: n.presses, waits: n.waits, effort: n.effort, cost, end: n.hist });
      }
      continue;
    }

    const moves: { ev: GestureEvent; add: number }[] = [];
    for (const id of n.s.held) moves.push({ ev: { key: id, down: false }, add: 0 });
    if (canExpire(layout, n.s)) moves.push({ ev: { wait: true }, add: model.wait });
    if (n.presses < opts.maxPresses && n.s.held.length < maxHeld) {
      for (const key of usable) {
        if (n.s.held.includes(key.id)) continue;
        const add = pressCost(layout, model, key.id, n.hist, n.s.held);
        if (add !== Infinity) moves.push({ ev: { key: key.id, down: true }, add });
      }
    }

    for (const { ev, add } of moves) {
      const r = feed(layout, n.s, ev, false);
      if (r.out.includes(BACKSPACE)) continue;
      const emitted = n.emitted + r.out;
      if (!target.startsWith(emitted)) continue;
      if (emitted === '' ? !code.startsWith(r.state.buffer) : r.state.buffer !== '') continue;
      if (prefixes && r.state.chord.length > 0 && !prefixes.has(r.state.chord.join(','))) continue;
      // A pause long enough for the timeout also lets the finger recover.
      const hist = isWait(ev) ? NO_HISTORY : ev.down ? { last: ev.key, prev: n.hist.last } : n.hist;
      const presses = n.presses + (!isWait(ev) && ev.down ? 1 : 0);
      const waits = n.waits + (isWait(ev) ? 1 : 0);
      const effort = n.effort + add;
      // Releases are free; the epsilon keeps them ordered after the press that preceded them.
      const p = costOf(opts, presses, effort) + (n.depth + 1) * 1e-6;
      const nk = nodeKey(r.state, hist, emitted);
      if (p >= (best.get(nk) ?? Infinity)) continue;
      best.set(nk, p);
      heap.push(p, { s: r.state, hist, emitted, presses, waits, effort, depth: n.depth + 1, parent: n, ev });
    }
  }
  return found;
}

/** Best gesture for a character from a neutral start (for cheat sheets). */
export function bestGesture(layout: LayoutConfig, model: EffortModel, ch: string, opts = DEFAULT_SEARCH): Plan | null {
  let best: Plan | null = null;
  for (const plan of searchGestures(layout, model, ch, NO_HISTORY, opts).values()) {
    if (!best || plan.cost < best.cost) best = plan;
  }
  return best;
}

/**
 * Every tap-only gesture (one key down at a time) that types `ch` from an idle
 * interpreter within `maxPresses`, fewest presses first, then least effort.
 * Gestures that revisit a state (a pause that cancels, a shift that is dropped)
 * are skipped: they only pad a shorter gesture.
 */
export function tapGestures(layout: LayoutConfig, model: EffortModel, ch: string, maxPresses = 6): Plan[] {
  const code = ch === ' ' ? '' : encode(ch);
  if (code === null) return [];
  const usable = layout.keys.filter((k) => Object.values(k.layers).some((a) => a.type !== 'none'));
  const plans: Plan[] = [];
  const events: GestureEvent[] = [];
  const seen = new Set<string>();
  const stateKey = (s: State, emitted: string) => nodeKey(s, NO_HISTORY, emitted);

  const visit = (s: State, emitted: string, hist: History, presses: number, waits: number, effort: number) => {
    if (presses > 0 && emitted === ch && isIdle(s)) {
      plans.push({ events: [...events], presses, waits, effort, cost: presses * 1000 + effort, end: hist });
      return;
    }
    const tryMove = (evs: GestureEvent[], add: number, nextHist: History, dp: number, dw: number) => {
      let st = s;
      let out = '';
      for (const ev of evs) {
        const r = feed(layout, st, ev, false);
        st = r.state;
        out += r.out;
      }
      if (out.includes(BACKSPACE)) return;
      const em = emitted + out;
      if (!ch.startsWith(em)) return;
      if (em === '' ? !code.startsWith(st.buffer) : st.buffer !== '') return;
      const k = stateKey(st, em);
      if (seen.has(k)) return;
      seen.add(k);
      events.push(...evs);
      visit(st, em, nextHist, presses + dp, waits + dw, effort + add);
      events.length -= evs.length;
      seen.delete(k);
    };
    if (canExpire(layout, s)) tryMove([{ wait: true }], model.wait, NO_HISTORY, 0, 1);
    if (presses >= maxPresses) return;
    for (const key of usable) {
      const add = pressCost(layout, model, key.id, hist, []);
      tryMove([{ key: key.id, down: true }, { key: key.id, down: false }], add, { last: key.id, prev: hist.last }, 1, 0);
    }
  };

  const root = initialState();
  seen.add(stateKey(root, ''));
  visit(root, '', NO_HISTORY, 0, 0, 0);
  return plans.sort((a, b) => a.cost - b.cost);
}

/** "·· then ⇧↓ ·– ·– ⇧↑" style rendering of a gesture. */
export function formatGesture(events: GestureEvent[], label: (id: string) => string): string {
  const parts: string[] = [];
  for (let i = 0; i < events.length; i++) {
    const ev = events[i];
    const next = events[i + 1];
    if (isWait(ev)) {
      parts.push('⏱');
    } else if (ev.down && next && !isWait(next) && !next.down && next.key === ev.key) {
      parts.push(label(ev.key));
      i++;
    } else {
      parts.push(`${label(ev.key)}${ev.down ? '↓' : '↑'}`);
    }
  }
  return parts.join(' ');
}

// ---------------------------------------------------------------------------

export interface CharStat {
  ch: string;
  count: number;
  presses: number;
  effort: number;
  waits: number;
  gesture: GestureEvent[];
}

export interface Analysis {
  layoutId: string;
  /** Characters analysed (after normalisation, excluding unsupported). */
  chars: number;
  presses: number;
  effort: number;
  pressesPerChar: number;
  /** Timeouts waited for. */
  waits: number;
  effortPerChar: number;
  sameFinger: number;
  sameKey: number;
  /** Characters this layout cannot type (within maxPresses), with counts. */
  unreachable: Map<string, number>;
  /** Characters with no Morse code at all, with counts. */
  unsupported: Map<string, number>;
  keyPresses: Record<string, number>;
  fingerPresses: Record<string, number>;
  perChar: CharStat[];
}

export function normalizeText(text: string): string {
  return text.toUpperCase().replace(/\s+/g, ' ').trim();
}

export function analyzeText(
  layout: LayoutConfig,
  model: EffortModel,
  text: string,
  opts: SearchOptions = DEFAULT_SEARCH,
): Analysis {
  const norm = normalizeText(text);
  const memo = new Map<string, Map<string, Plan>>();
  const never = new Set<string>(); // reachability does not depend on the start keys
  const plans = (ch: string, start: History) => {
    if (never.has(ch)) return new Map<string, Plan>();
    const k = `${ch}|${historyKey(start)}`;
    let m = memo.get(k);
    if (!m) {
      m = searchGestures(layout, model, ch, start, opts);
      memo.set(k, m);
      if (m.size === 0) never.add(ch);
    }
    return m;
  };

  const unreachable = new Map<string, number>();
  const unsupported = new Map<string, number>();
  const bump = (m: Map<string, number>, ch: string) => m.set(ch, (m.get(ch) ?? 0) + 1);

  // Viterbi over the last two keys pressed (keyed by historyKey).
  type Back = Map<string, { prev: string; plan: Plan }>;
  let dp = new Map<string, { cost: number; hist: History }>([[historyKey(NO_HISTORY), { cost: 0, hist: NO_HISTORY }]]);
  const backs: { ch: string; back: Back }[] = [];

  for (const ch of norm) {
    if (ch !== ' ' && !encode(ch)) {
      bump(unsupported, ch);
      continue;
    }
    const next = new Map<string, { cost: number; hist: History }>();
    const back: Back = new Map();
    for (const [prev, { cost, hist }] of dp) {
      for (const [end, plan] of plans(ch, hist)) {
        const c = cost + plan.cost;
        if (c < (next.get(end)?.cost ?? Infinity)) {
          next.set(end, { cost: c, hist: plan.end });
          back.set(end, { prev, plan });
        }
      }
    }
    if (next.size === 0) {
      bump(unreachable, ch);
      continue;
    }
    dp = next;
    backs.push({ ch, back });
  }

  // Backtrack the cheapest path.
  let end = '';
  let best = Infinity;
  for (const [k, { cost: c }] of dp) {
    if (c < best) {
      best = c;
      end = k;
    }
  }
  const chosen: { ch: string; plan: Plan }[] = [];
  for (let i = backs.length - 1; i >= 0; i--) {
    const b = backs[i].back.get(end)!;
    chosen.push({ ch: backs[i].ch, plan: b.plan });
    end = b.prev;
  }
  chosen.reverse();

  // Stats over the chosen key stream.
  const keyPresses: Record<string, number> = {};
  const fingerPresses: Record<string, number> = {};
  const perChar = new Map<string, CharStat>();
  let presses = 0;
  let waits = 0;
  let effort = 0;
  let sameFinger = 0;
  let sameKey = 0;
  let last: string | null = null;
  for (const { ch, plan } of chosen) {
    presses += plan.presses;
    waits += plan.waits;
    effort += plan.effort;
    for (const ev of plan.events) {
      if (isWait(ev)) {
        last = null;
        continue;
      }
      if (!ev.down) continue;
      const key = keyById(layout, ev.key)!;
      keyPresses[key.id] = (keyPresses[key.id] ?? 0) + 1;
      const f = fingerId(key);
      fingerPresses[f] = (fingerPresses[f] ?? 0) + 1;
      if (last) {
        const prev: KeyDef = keyById(layout, last)!;
        if (prev.id === key.id) sameKey++;
        else if (fingerId(prev) === f) sameFinger++;
      }
      last = key.id;
    }
    const st = perChar.get(ch);
    if (st) {
      st.count++;
      st.presses += plan.presses;
      st.waits += plan.waits;
      st.effort += plan.effort;
    } else {
      perChar.set(ch, { ch, count: 1, presses: plan.presses, waits: plan.waits, effort: plan.effort, gesture: plan.events });
    }
  }

  const chars = chosen.length;
  return {
    layoutId: layout.id,
    chars,
    presses,
    effort,
    pressesPerChar: chars ? presses / chars : 0,
    waits,
    effortPerChar: chars ? effort / chars : 0,
    sameFinger,
    sameKey,
    unreachable,
    unsupported,
    keyPresses,
    fingerPresses,
    perChar: [...perChar.values()].sort((a, b) => b.effort - a.effort),
  };
}
