// These sequences double as test vectors for the C++ port.
import { describe, expect, it } from 'vitest';
import { canExpire, expire, initialState, NAV_CODES, run, step } from './interpreter';
import { analyzeText, bestGesture, tapGestures } from './analyze';
import { DEFAULT_EFFORT, pressCost } from './effort';
import { complexity, RULES } from './complexity';
import { chordInversions1, dotDashCommit1, dotDashDoubleLast1, dotDashDoubleAll, dotDashDoubleFirst1, dotDashShift1, threeKeyBaseline } from '../layouts/builtin';
import type { GestureEvent, KeyEvent, LayoutConfig } from './types';

const tap = (...ids: string[]): KeyEvent[] => ids.flatMap((key) => [{ key, down: true }, { key, down: false }]);
const down = (key: string): KeyEvent => ({ key, down: true });
const up = (key: string): KeyEvent => ({ key, down: false });
const WAIT: GestureEvent = { wait: true };
const h = (last: string | null, prev: string | null = null) => ({ last, prev });

// dot-dash-shift-1 keys (R2C2 is unused)
const DOT = 'r1c1', COMMIT = 'r1c2', DASH = 'r1c3', DOTDASH = 'r2c1', SPARE = 'r2c2', DASHDOT = 'r2c3';

describe('dot-dash-shift-1', () => {
  const type = (events: GestureEvent[]) => run(dotDashShift1, events).text;

  it('types two-stroke letters', () => {
    expect(type(tap(DOT, COMMIT))).toBe('E');
    expect(type(tap(DOT, DOT))).toBe('I');
    expect(type(tap(DOT, DASH))).toBe('A');
    expect(type(tap(DASH, DOT))).toBe('N');
    expect(type(tap(DASHDOT, DOT))).toBe('D');
    expect(type(tap(DASH, COMMIT))).toBe('T');
    expect(type(tap(DOTDASH, DOT))).toBe('R');
  });

  it('commit pressed first shifts the next stroke', () => {
    expect(type(tap(COMMIT, DOTDASH, DOT))).toBe('S'); // ·· ·
    expect(type(tap(COMMIT, DOTDASH, DASH))).toBe('U'); // ·· –
    expect(type(tap(COMMIT, DOTDASH, DOTDASH))).toBe('V'); // ·· ·–
    expect(type(tap(COMMIT, DASHDOT, DOT))).toBe('G'); // –– ·
    expect(type(tap(COMMIT, DASHDOT, DASH))).toBe('O'); // –– –
    expect(type(tap(COMMIT, DOT, DOT))).toBe('S'); // ·· ·
    expect(type(tap(COMMIT, DASH, DASH))).toBe('O'); // –– –
    expect(type(tap(COMMIT, DOT, DOTDASH))).toBe('V'); // ·· then unshifted ·–
  });

  it('commit held first keeps shift for every stroke while down', () => {
    expect(type([down(COMMIT), ...tap(DOTDASH, DOTDASH), up(COMMIT)])).toBe('H'); // ·· ··
    expect(type([down(COMMIT), ...tap(DASHDOT, DOT), up(COMMIT)])).toBe('Z'); // –– ··
    expect(type([down(COMMIT), ...tap(DOT, DOTDASH), up(COMMIT)])).toBe('H'); // ·· ··
  });

  it('commit after a shifted stroke shifts again instead of committing', () => {
    expect(type(tap(COMMIT, DOT, COMMIT, DOT))).toBe('H'); // ·· ·· — same as shift held over · ·
    expect(type([down(COMMIT), ...tap(DOT, DOT), up(COMMIT)])).toBe('H');
    expect(type(tap(COMMIT, DASH, COMMIT, DOT))).toBe('Z'); // –– ··
  });

  it('commit only commits a single · or –', () => {
    expect(type(tap(DOT, COMMIT))).toBe('E');
    expect(type(tap(DASH, COMMIT))).toBe('T');
    expect(type(tap(COMMIT, DOT, DOT))).toBe('S'); // ·· · — the second · is unshifted
  });

  it('commit after a pair key shifts the next stroke', () => {
    expect(type(tap(DOTDASH, COMMIT, DOT))).toBe('L'); // ·– ··
    expect(type(tap(DOTDASH, COMMIT, DASH))).toBe('J'); // ·– ––
    expect(type(tap(DASHDOT, COMMIT, DOT))).toBe('B'); // –· ··
    expect(type(tap(DASHDOT, COMMIT, DASH))).toBe('Y'); // –· ––
    expect(type([...tap(DOTDASH, COMMIT), WAIT])).toBe(''); // ·– alone is never A
  });

  it('releasing a held commit-shift ends it', () => {
    expect(type([down(COMMIT), ...tap(DOTDASH), up(COMMIT), ...tap(DOTDASH)])).toBe('V'); // ·· then ·–
  });

  it('commit held and released alone still shifts the next stroke', () => {
    expect(type([down(COMMIT), up(COMMIT), ...tap(DOTDASH, DOT)])).toBe('S');
  });

  it('shift ends after one stroke', () => {
    expect(type(tap(COMMIT, DOTDASH, DOTDASH, DOT, COMMIT))).toBe('VE');
  });

  it('commit twice is a space', () => {
    expect(type(tap(DOT, COMMIT, COMMIT, COMMIT, DASH, COMMIT))).toBe('E T');
  });

  it('the spare key does nothing', () => {
    expect(type(tap(SPARE, DOT, SPARE, COMMIT))).toBe('E');
  });

  it('a pause cancels an incomplete letter and sends nothing', () => {
    expect(type([...tap(DOT), WAIT])).toBe('');
    expect(type([...tap(DASHDOT), WAIT, ...tap(DASH, COMMIT)])).toBe('T');
    expect(type([...tap(DOT, DOT), WAIT])).toBe('I'); // nothing pending, pause does nothing
  });

  it('a pause drops a commit-armed shift', () => {
    expect(type([...tap(COMMIT), WAIT, ...tap(DOT, COMMIT)])).toBe('E');
    expect(type([...tap(COMMIT, DOTDASH), WAIT, ...tap(DOT, COMMIT)])).toBe('E');
  });

  it('the timeout waits while a key is held', () => {
    const s = step(dotDashShift1, initialState(), down(DOT)).state;
    expect(canExpire(dotDashShift1, s)).toBe(false);
    expect(expire(dotDashShift1, s).out).toBe('');
  });

  it('timeoutAction commit finishes the letter instead', () => {
    const l = { ...dotDashShift1, timeoutAction: 'commit' as const };
    expect(run(l, [...tap(DOT), WAIT, ...tap(DASHDOT), WAIT]).text).toBe('EN');
  });

  it('timeout off ignores pauses', () => {
    const l = { ...dotDashShift1, timeoutMs: 0 };
    expect(run(l, [...tap(DOT), WAIT, ...tap(DASH)]).text).toBe('A');
  });

  it('rolling presses act on key-down', () => {
    expect(type([down(DOT), down(DASH), up(DOT), up(DASH)])).toBe('A');
  });
});

// The engine still supports a dedicated shift key; tested on a variant with one on R2C2.
const SHIFT = SPARE;
const withShiftKey: LayoutConfig = {
  ...dotDashShift1,
  keys: dotDashShift1.keys.map((k) =>
    k.id === SHIFT ? { ...k, layers: { base: { type: 'modifier', layer: 'shift', mode: 'both' } } } : k,
  ),
};

describe('modifier key', () => {
  const type = (events: GestureEvent[]) => run(withShiftKey, events).text;

  it('shift held changes the pair keys', () => {
    expect(type([down(SHIFT), ...tap(DOTDASH, DOTDASH), up(SHIFT)])).toBe('H');
    expect(type([down(SHIFT), ...tap(DASHDOT), up(SHIFT), ...tap(DOT)])).toBe('G');
  });

  it('shift tapped is a one-shot for the next stroke only', () => {
    expect(type(tap(SHIFT, DOTDASH, DOTDASH))).toBe('V'); // ·· then ·– = ···–
    expect(type(tap(DOTDASH, SHIFT, DOTDASH))).toBe('L'); // ·– then ·· = ·–··
    expect(type(tap(SHIFT, SHIFT, DOT, COMMIT))).toBe('E'); // second tap cancels
  });

  it('a pause drops an armed one-shot', () => {
    expect(type([...tap(SHIFT), WAIT, ...tap(DOT, COMMIT)])).toBe('E');
  });

  it('cannot press a key with the finger that is holding shift', () => {
    expect(pressCost(withShiftKey, DEFAULT_EFFORT, COMMIT, h(null), [SHIFT])).toBe(Infinity);
  });
});

describe('chord-inversions-1', () => {
  const type = (events: GestureEvent[]) => run(chordInversions1, events).text;
  const A = 'r1c1', C = 'r1c2', B = 'r1c3';

  it('resolves on release and respects order', () => {
    expect(type([down(A), down(B), up(A), up(B), ...tap(C)])).toBe('A');
    expect(type([down(B), down(A), up(B), up(A), ...tap(C)])).toBe('N');
    expect(type([down(A), down(C), up(C), up(A)])).toBe('E');
  });
});

describe('analyzer', () => {
  it('never uses a pause on dot-dash-shift-1', () => {
    const strokes = { optimize: 'strokes' as const, maxPresses: 6 };
    expect(analyzeText(dotDashShift1, DEFAULT_EFFORT, 'THE QUICK BROWN FOX', strokes).waits).toBe(0);
  });

  it('finds two-stroke gestures for dot-dash-shift-1', () => {
    for (const ch of 'EITANMDRW') expect(bestGesture(dotDashShift1, DEFAULT_EFFORT, ch)?.presses, ch).toBe(2);
    expect(bestGesture(dotDashShift1, DEFAULT_EFFORT, 'V')?.presses).toBe(3);
    expect(bestGesture(dotDashShift1, DEFAULT_EFFORT, ' ')?.presses).toBe(2);
  });

  it('lists tap-only alternatives, shortest first, without padded loops', () => {
    const keys = (ch: string) => tapGestures(dotDashShift1, DEFAULT_EFFORT, ch).map((p) => p.events.filter((e) => 'key' in e && e.down).map((e) => 'key' in e && e.key).join(' '));
    expect(keys('R')).toEqual([`${DOT} ${DASHDOT}`, `${DOTDASH} ${DOT}`]);
    expect(keys('E')).toEqual([`${DOT} ${COMMIT}`]); // no "· pause · ⏎"
    expect(tapGestures(dotDashShift1, DEFAULT_EFFORT, 'H').every((p) => p.presses === 4)).toBe(true);
  });

  it('baseline costs code length + 1, or code length and a pause', () => {
    const noTimeout = { ...threeKeyBaseline, timeoutMs: 0 };
    expect(bestGesture(noTimeout, DEFAULT_EFFORT, 'H')?.presses).toBe(5);
    expect(analyzeText(noTimeout, DEFAULT_EFFORT, 'ET').presses).toBe(4);
    const strokes = { optimize: 'strokes' as const, maxPresses: 6 };
    const h = bestGesture(threeKeyBaseline, DEFAULT_EFFORT, 'H', strokes)!;
    expect([h.presses, h.waits]).toEqual([4, 1]);
  });

  it('same finger travel costs more than switching fingers', () => {
    const cross = pressCost(dotDashShift1, DEFAULT_EFFORT, 'r1c3', h('r2c1'), []);
    const same = pressCost(dotDashShift1, DEFAULT_EFFORT, 'r1c3', h('r2c3'), []);
    expect(cross).toBeLessThan(same);
  });

  it('charges a same-finger skipgram', () => {
    const plain = pressCost(dotDashShift1, DEFAULT_EFFORT, DOT, h(SHIFT, DASH), []);
    const skip = pressCost(dotDashShift1, DEFAULT_EFFORT, DOT, h(SHIFT, DOTDASH), []);
    expect(skip).toBeGreaterThan(plain);
  });

  it('never pads a letter with a pointless one-shot', () => {
    const a = analyzeText(dotDashShift1, DEFAULT_EFFORT, 'HE');
    expect(a.perChar.find((c) => c.ch === 'E')!.presses).toBe(2);
  });
});

describe('complexity', () => {
  const score = (events: GestureEvent[]) => Math.round(complexity(dotDashShift1, events).score * 100);
  it('scores gestures from 1 down', () => {
    expect(score(tap(DOT, COMMIT))).toBe(100); // roll along the row
    expect(score(tap(DOT, DOT))).toBe(90); // same key
    expect(score(tap(DOTDASH, DOT))).toBe(80); // row change, same column
    expect(score(tap(DOT, SPARE))).toBe(90); // row change, other column
    expect(score(tap(COMMIT, DOT, COMMIT, DOT))).toBe(80); // two extra presses
    expect(score([down(COMMIT), ...tap(DOT, DOT), up(COMMIT)])).toBe(60); // held; then extra + held + same key
  });

  it('easy rolls cost nothing', () => {
    // The default rules, on dot-dash-double-last-1's keys: ·– ⏎⏎ –· on top, · ⏎ – below
    const d = (events: GestureEvent[]) => Math.round(complexity(dotDashDoubleLast1, events, RULES).score * 100);
    const PAIR = 'r1c1', DBL = 'r1c2', RPAIR = 'r1c3', D = 'r2c1', C = 'r2c2', H = 'r2c3';
    expect(d(tap(RPAIR, D, DBL))).toBe(100); // C3 → ⏎⏎ → C1, one motion
    expect(d(tap(H, PAIR, C))).toBe(100); // – ·– ⏎ = K
    expect(d(tap(D, RPAIR, D, C))).toBe(90); // roll, then a third stroke
    expect(d(tap(D, D, DBL))).toBe(90); // same key; the rolled commit is free
    expect(d(tap(D, H, D, C))).toBe(90); // only two symbol keys per roll
  });

  it('dot-dash-double-last-1 scores from one stroke', () => {
    const d = (events: GestureEvent[]) => Math.round(complexity(dotDashDoubleLast1, events).score * 100);
    const PAIR = 'r1c1', DBL = 'r1c2', RPAIR = 'r1c3', D = 'r2c1', C = 'r2c2', H = 'r2c3';
    expect(d(tap(D, C))).toBe(100); // E: one stroke, commit rolled in
    expect(d(tap(H, D, DBL))).toBe(100); // D: – ⏎⏎ · rolled along the row
    expect(d(tap(D, D, DBL))).toBe(90); // S: an extra stroke, same key
    expect(d(tap(PAIR, D, DBL))).toBe(80); // L: an extra stroke, same column
    expect(d(tap(RPAIR, D, DBL))).toBe(100); // C3 → ⏎⏎ → C1 across rows
    expect(d(tap(D, H, D, C))).toBe(90); // roll, then an extra stroke
    expect(complexity(dotDashDoubleLast1, tap(H, D, DBL)).rolled).toEqual([false, true, true]);
  });
});

describe('dot-dash-commit-1', () => {
  const type = (events: GestureEvent[]) => run(dotDashCommit1, events).text;

  it('letters of any length end on commit', () => {
    expect(type(tap(DOT, COMMIT))).toBe('E');
    expect(type(tap(DOT, DOT, DOT, DOT, COMMIT))).toBe('H');
    expect(type(tap(DOTDASH, DOT, COMMIT))).toBe('R');
    expect(type(tap(DASH, DASH, DASH, DASH, DASH, COMMIT))).toBe('0');
  });

  it('commit rolls with the last symbol, before or after', () => {
    expect(type([...tap(DOT), down(COMMIT), down(DOT), up(DOT), up(COMMIT)])).toBe('I'); // ⏎ first
    expect(type([...tap(DOT), down(DOT), down(COMMIT), up(DOT), up(COMMIT)])).toBe('I'); // ⏎ after
    expect(type([down(COMMIT), ...tap(DOT, DASH), up(COMMIT)])).toBe('A'); // held over the letter
  });

  it('commit sends on release', () => {
    const s = run(dotDashCommit1, [...tap(DOT), down(COMMIT)]);
    expect(s.text).toBe('');
    expect(s.state.buffer).toBe('.');
  });

  it('double commit is a space', () => {
    expect(type(tap(DOT, COMMIT, COMMIT, DASH, COMMIT))).toBe('E T');
  });

  it('a pause cancels, but not while commit is held', () => {
    expect(type([...tap(DOT), WAIT, ...tap(DASH, COMMIT)])).toBe('T');
    const s = run(dotDashCommit1, [...tap(DOT), down(COMMIT)]).state;
    expect(canExpire(dotDashCommit1, s)).toBe(false);
  });
});

describe('dot-dash-double-last-1', () => {
  // Rows swapped: ·– spare→⏎⏎ –· on top, · ⏎ – below.
  const PAIR = 'r1c1', DBL = 'r1c2', RPAIR = 'r1c3', D = 'r2c1', C = 'r2c2', H = 'r2c3';
  const type = (events: GestureEvent[]) => run(dotDashDoubleLast1, events).text;

  it('double commit repeats the last stroke, then commits', () => {
    expect(type(tap(D, DBL))).toBe('I');
    expect(type(tap(H, DBL))).toBe('M');
    expect(type(tap(RPAIR, DBL))).toBe('C'); // –·–·
    expect(type(tap(D, D, DBL))).toBe('S'); // ·· + ·
    expect(type(tap(H, PAIR, DBL))).toBe('#'); // –·– + ·– is not Morse (UNKNOWN)
    expect(type(tap(D, C))).toBe('E');
  });

  it('double commit rolls like commit after the first symbol', () => {
    expect(type([...tap(H), down(H), down(DBL), up(H), up(DBL)])).toBe('O'); // –– + –
    expect(type([...tap(D), down(D), down(DBL), up(D), up(DBL)])).toBe('S');
    expect(type([...tap(D), down(DBL), ...tap(H), up(DBL)])).toBe('W'); // ⏎⏎ rolled before the last symbol: ·– + –
  });

  it('numbers: hold ⏎⏎ and tap · or –, filled up to 5 with the opposite', () => {
    const num = (k: string, n: number) => type([down(DBL), ...tap(...Array(n).fill(k)), up(DBL)]);
    expect([1, 2, 3, 4, 5].map((n) => num(D, n)).join('')).toBe('12345');
    expect([1, 2, 3, 4, 5].map((n) => num(H, n)).join('')).toBe('67890');
    expect(type([down(DBL), ...tap(PAIR, RPAIR, D), up(DBL)])).toBe('1'); // only · and – count
    expect(type([down(DBL), ...tap(D, D, D, D, D, D), up(DBL)])).toBe('#'); // 6 elements: not a number
    expect(type([down(DBL), up(DBL)])).toBe(''); // alone: still a backspace
    expect(type([...tap(D, C), down(DBL), up(DBL)])).toBe('');
    expect(type([...tap(D, C), down(DBL), down(C), up(C), up(DBL)])).toBe('E\n'); // still a return with ⏎
    expect(type([down(DBL), ...tap(D, D), up(DBL), ...tap(H, C)])).toBe('2T');
  });

  it('arrows: ⏎ then · until ·–', () => {
    const [L, R, U, Dn] = [NAV_CODES.left, NAV_CODES.right, NAV_CODES.up, NAV_CODES.down];
    const arrows = [down(C), ...tap(D), up(C)];
    expect(type([...arrows, ...tap(D, C, H, DBL)])).toBe(L + Dn + R + U);
    expect(type([...arrows, ...tap(PAIR, D, C)])).toBe('E'); // ·– exits; back to letters
    expect(type([...arrows, down(RPAIR), ...tap(D), up(RPAIR)])).toBe('\x11' + L); // shift held
    expect(type([...arrows, ...tap(RPAIR), down(RPAIR), ...tap(H), up(RPAIR), ...tap(H)])).toBe('\x14' + R + R); // 2nd press: option
    expect(type([...arrows, ...tap(RPAIR, RPAIR), down(RPAIR), ...tap(H), up(RPAIR)])).toBe('\x15' + R); // 3: shift option
    expect(type([...arrows, ...tap(RPAIR, RPAIR, RPAIR), down(RPAIR), ...tap(H), up(RPAIR)])).toBe('\x12' + R); // 4: command
    expect(type([...arrows, ...tap(...Array(6).fill(RPAIR)), down(RPAIR), ...tap(H), up(RPAIR)])).toBe('\x17' + R); // 7: all three
    expect(type([...arrows, ...tap(RPAIR), { wait: true }, down(RPAIR), ...tap(H), up(RPAIR)])).toBe('\x11' + R); // too slow: starts over
    expect(type([...arrows, ...tap(RPAIR), ...tap(H), down(RPAIR), ...tap(H), up(RPAIR)])).toBe(R + '\x11' + R); // another key: starts over
    expect(type([...arrows, down(RPAIR), ...tap(H, H), up(RPAIR)])).toBe('\x11' + R + '\x11' + R); // held over several keys
    expect(type([...tap(D), down(C), down(D), up(D), up(C)])).toBe('I'); // ⏎ after a symbol still rolls
    expect(type([down(C), ...tap(H), up(C)])).toBe('T'); // ⏎ then – (no mode on –)
    expect(type([down(C), up(C)])).toBe(' ');
  });

  it('arrows: with a modifier held, ·– is backspace instead of exit', () => {
    const arrows = [down(C), ...tap(D), up(C)];
    const raw = (events: GestureEvent[]) => {
      let state = initialState();
      let out = '';
      for (const ev of events) {
        const r = 'wait' in ev ? expire(dotDashDoubleLast1, state) : step(dotDashDoubleLast1, state, ev);
        state = r.state;
        out += r.out;
      }
      return out;
    };
    // ⏎ + ·, then –· –· –· –·+·–: command backspace (delete to the start of the line)
    expect(raw([...arrows, ...tap(RPAIR, RPAIR, RPAIR), down(RPAIR), ...tap(PAIR), up(RPAIR)])).toBe('\x12\b');
    expect(raw([...arrows, down(RPAIR), ...tap(PAIR), up(RPAIR), ...tap(D)])).toBe('\x11\b' + NAV_CODES.left); // still in arrows
    // In the text: command deletes the line, option a word.
    const line = [...tap(D, C, H, C, C, D, C)]; // "ET E"
    expect(type([...line, ...arrows, ...tap(RPAIR, RPAIR, RPAIR), down(RPAIR), ...tap(PAIR), up(RPAIR)])).toBe('');
    expect(type([...line, ...arrows, ...tap(RPAIR), down(RPAIR), ...tap(PAIR), up(RPAIR)])).toBe('ET ');
  });

  it('on an empty letter commit is a space and double commit a backspace', () => {
    expect(type(tap(D, C, C, H, C))).toBe('E T');
    expect(type(tap(D, C, H, C, DBL))).toBe('E');
    expect(type(tap(D, C, C, DBL, DBL))).toBe('');
  });

  it('commit and double commit together are a return', () => {
    expect(type([...tap(D, C), down(C), down(DBL), up(C), up(DBL), ...tap(H, C)])).toBe('E\nT');
    expect(type([...tap(D, C), down(DBL), down(C), up(C), up(DBL)])).toBe('E\n'); // either order
    expect(type([...tap(D, H), down(C), down(DBL), up(DBL), up(C)])).toBe('A\n'); // pending letter goes first
  });
});

describe('dot-dash-double-all', () => {
  const PAIR = 'r1c1', DBL = 'r1c2', RPAIR = 'r1c3', D = 'r2c1', C = 'r2c2', H = 'r2c3';
  const type = (events: GestureEvent[]) => run(dotDashDoubleAll, events).text;

  it('double commit repeats the whole letter, then commits', () => {
    expect(type(tap(D, DBL))).toBe('I');
    expect(type(tap(D, D, DBL))).toBe('H'); // ·· + ··
    expect(type(tap(H, D, DBL))).toBe('C'); // –· + –·
    expect(type(tap(RPAIR, DBL))).toBe('C');
    expect(type(tap(D, H, D, DBL))).toBe('"'); // ·–· + ·–·
    expect(type(tap(PAIR, DBL))).toBe('#'); // ·– + ·– is not Morse
    expect(type(tap(PAIR, C))).toBe('A');
  });
});

describe('dot-dash-double-first-1', () => {
  const PAIR = 'r1c1', DBL = 'r1c2', RPAIR = 'r1c3', D = 'r2c1', C = 'r2c2', H = 'r2c3';
  const type = (events: GestureEvent[]) => run(dotDashDoubleFirst1, events).text;

  it('double commit repeats the first stroke right after itself, then commits', () => {
    expect(type(tap(D, DBL))).toBe('I');
    expect(type(tap(D, H, DBL))).toBe('U'); // · · –
    expect(type(tap(H, D, DBL))).toBe('G'); // – – ·
    expect(type(tap(RPAIR, D, DBL))).toBe('#'); // –· –· · is not Morse
    expect(type(tap(PAIR, D, DBL))).toBe('+'); // ·– ·– · = ·–·–·
    expect(type(tap(H, PAIR, DBL))).toBe('Q'); // – – ·–
    expect(type(tap(D, H, C))).toBe('A'); // plain commit unchanged
  });
});
