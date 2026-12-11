// Same table as morse/src/code/morse_code.cpp.
export const MORSE: ReadonlyArray<readonly [string, string]> = [
  ['.-', 'A'], ['-...', 'B'], ['-.-.', 'C'], ['-..', 'D'], ['.', 'E'],
  ['..-.', 'F'], ['--.', 'G'], ['....', 'H'], ['..', 'I'], ['.---', 'J'],
  ['-.-', 'K'], ['.-..', 'L'], ['--', 'M'], ['-.', 'N'], ['---', 'O'],
  ['.--.', 'P'], ['--.-', 'Q'], ['.-.', 'R'], ['...', 'S'], ['-', 'T'],
  ['..-', 'U'], ['...-', 'V'], ['.--', 'W'], ['-..-', 'X'], ['-.--', 'Y'],
  ['--..', 'Z'],

  ['-----', '0'], ['.----', '1'], ['..---', '2'], ['...--', '3'], ['....-', '4'],
  ['.....', '5'], ['-....', '6'], ['--...', '7'], ['---..', '8'], ['----.', '9'],

  ['.-.-.-', '.'], ['--..--', ','], ['..--..', '?'], ['.----.', "'"], ['-.-.--', '!'],
  ['-..-.', '/'], ['-.--.', '('], ['-.--.-', ')'], ['.-...', '&'], ['---...', ':'],
  ['-.-.-.', ';'], ['-...-', '='], ['.-.-.', '+'], ['-....-', '-'], ['..--.-', '_'],
  ['.-..-.', '"'], ['...-..-', '$'], ['.--.-.', '@'],
];

const DECODE = new Map(MORSE);
const ENCODE = new Map(MORSE.map(([p, c]) => [c, p]));

export const decode = (pattern: string): string | null => DECODE.get(pattern) ?? null;
export const encode = (ch: string): string | null => ENCODE.get(ch.toUpperCase()) ?? null;

/** ".-" → "·–" for display. */
export const pretty = (pattern: string): string => pattern.replace(/\./g, '·').replace(/-/g, '–');
