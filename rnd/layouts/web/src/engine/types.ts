import type { Rules } from './complexity';

// Layout model. Everything here is plain data so a layout can be stored as
// JSON, edited in the app and later mirrored as const structs in C++.

/** What a key (or chord) does when it fires. */
export type Action =
  /** Append Morse elements ('.' and '-') to the letter buffer. `commit` ends the letter right after. */
  | { type: 'elements'; value: string; commit?: boolean }
  /**
   * End the current letter. On an empty letter (nothing typed, no layer armed) it does
   * `whenEmpty` if given, otherwise LayoutConfig.commitOnEmpty. Right after a stroke
   * taken in a non-base layer it does `whenShifted` if given. With `maxElements`, a buffer
   * longer than that does `whenLonger` instead of committing. With `onRelease` it acts when
   * the key comes up, so symbols pressed while it is down (rolled before or after) still
   * belong to the letter. With `repeat` it doubles before committing: `last` repeats
   * the letter's last stroke (· ·– → · ·– ·–), `first` its first stroke, right after itself
   * (· ·– → · · ·–), `all` the whole letter (· ·– → · ·– · ·–). With `together`, pressing it
   * together with another on-release commit key (both down at once) does that action
   * instead of either commit, once, when the first of them comes up. With `pad`, a
   * letter shorter than that is filled up with the opposite of its last element first
   * (· · with pad 5 → · · – – –, the digit 2).
   */
  | {
      type: 'commit';
      whenEmpty?: Action;
      whenShifted?: Action;
      maxElements?: number;
      whenLonger?: Action;
      onRelease?: boolean;
      repeat?: 'first' | 'last' | 'all';
      together?: Action;
      pad?: number;
    }
  /** Arm `layer` for the next stroke only (stroke) or until the letter ends (letter). */
  | { type: 'layer'; layer: string; scope: 'stroke' | 'letter' }
  /** Switch to `layer` while held (hold), for the next stroke after a tap (oneshot), or both. */
  | { type: 'modifier'; layer: string; mode: ModifierMode }
  /** Emit a character directly (pending letter is committed first). */
  | { type: 'char'; value: string }
  | { type: 'space' }
  /** Cancel the pending letter, or delete the last character when nothing is pending. */
  | { type: 'backspace' }
  /** A key that isn't a character (an arrow, backspace), with the keyboard modifiers held at the time. */
  | { type: 'key'; key: NavKey }
  /**
   * A keyboard modifier key that counts presses: pressed n times in a row (taps, the
   * last one held, each within the timeout), it holds the modifiers whose bits are set
   * in n, bit i being mods[i]. With ['shift', 'alt', 'cmd']: 1 shift, 2 option,
   * 3 shift option, 4 command ... 7 all three. Only while that last press is held.
   */
  | { type: 'hold'; mods: KeyMod[] }
  /** Leave the persistent mode. */
  | { type: 'exit' }
  | { type: 'none' };

export type ModifierMode = 'hold' | 'oneshot' | 'both';
export type NavKey = 'left' | 'right' | 'up' | 'down' | 'backspace';
export type KeyMod = 'shift' | 'cmd' | 'alt' | 'ctrl';

/**
 * A set of key actions that replaces the layout's own while it is on. It starts with
 * an on-release commit key (`enter.prefix`) pressed first in a letter: by itself, or
 * followed by `enter.key` while the prefix is still down (that key only switches the
 * mode on). `until: 'release'` ends it when the prefix comes up; `'exit'` keeps it on
 * until an `exit` action.
 */
export interface ModeDef {
  id: string;
  name: string;
  description?: string;
  enter: { prefix: string; key?: string };
  until: 'release' | 'exit';
  /** Action per key id; keys not listed do nothing. */
  keys: Record<string, Action>;
  /** Actions that replace `keys` while a `hold` key holds a modifier. */
  whenModified?: Record<string, Action>;
  /** Held modes: what the prefix coming up does when the mode put symbols in the letter (default commit). */
  onRelease?: Action;
}

export type Finger = 'thumb' | 'index' | 'middle' | 'ring' | 'pinky';
export type Hand = 'L' | 'R';

export interface KeyDef {
  /** R#C#, 1-based, e.g. "r2c1". */
  id: string;
  row: number;
  col: number;
  finger: Finger;
  hand?: Hand;
  /** KeyboardEvent.code of the computer key that plays this key, e.g. "KeyJ". */
  bind: string;
  /** Action per layer. `base` is required; other layers fall back to `base`. */
  layers: { base: Action } & Record<string, Action>;
  /** Optional label override for the grid. */
  label?: string;
}

/** Multi-key combination, resolved when all keys of the chord are released. */
export interface ChordDef {
  /** Key ids in press order. */
  keys: string[];
  /** true: press order must match (inversions are different chords). */
  ordered: boolean;
  /** Layer the chord belongs to (default "base"). */
  layer?: string;
  action: Action;
}

export interface LayoutConfig {
  id: string;
  name: string;
  /** Layouts sharing interpreter behaviour, e.g. "dot-dash-shift". */
  family: string;
  description: string;
  rows: number;
  cols: number;
  /**
   * press: every key acts on key-down (rolling presses work naturally).
   * chord: keys collect until all non-modifier keys are up, then the ordered combination resolves.
   */
  resolve: 'press' | 'chord';
  /** Auto-commit after this many strokes; 0 means only explicit commits end a letter. */
  strokesPerLetter: number;
  /** What a commit with an empty buffer does. */
  commitOnEmpty: 'space' | 'none';
  /**
   * Pause (ms, with no keys held) after which an incomplete letter is finished
   * and an armed one-shot is dropped. 0 or absent = off.
   */
  timeoutMs?: number;
  /** What the timeout does with an incomplete letter (default commit). */
  timeoutAction?: 'commit' | 'cancel';
  keys: KeyDef[];
  chords?: ChordDef[];
  /** Modes, in the order their triggers are looked up. */
  modes?: ModeDef[];
  /** Changes to the cheat sheet's complexity rules (engine/complexity.ts RULES) for this layout. */
  scoring?: Partial<Rules>;
}

export interface KeyEvent {
  key: string;
  down: boolean;
}

/** The layout's timeout elapsed with nothing happening. */
export interface WaitEvent {
  wait: true;
}

/** One step of a gesture: a key event or a pause long enough for the timeout. */
export type GestureEvent = KeyEvent | WaitEvent;
