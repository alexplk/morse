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
   * instead of either commit, once, when the first of them comes up.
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
  | { type: 'none' };

export type ModifierMode = 'hold' | 'oneshot' | 'both';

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
