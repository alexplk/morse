import { useCallback, useEffect, useState } from 'react';

// The open tool and layout live in the URL hash (#layouts/<id>, #analyzer), so a
// link opens the same view. It works on static hosting (GitHub Pages).

export interface Route {
  tool: string;
  layout: string | null;
}

function parse(hash: string): Route | null {
  const [tool, layout] = hash.replace(/^#\/?/, '').split('/');
  if (!tool) return null;
  return { tool: decodeURIComponent(tool), layout: layout ? decodeURIComponent(layout) : null };
}

export const format = (r: Route) => `#${encodeURIComponent(r.tool)}${r.layout ? `/${encodeURIComponent(r.layout)}` : ''}`;

/** Route from the hash, falling back to `fallback` (e.g. what was open last time). */
export function useRoute(fallback: Route): [Route, (next: Route) => void] {
  const [route, setRoute] = useState<Route>(() => parse(location.hash) ?? fallback);

  useEffect(() => {
    // Write the starting route into the URL without adding a history entry.
    if (location.hash !== format(route)) history.replaceState(null, '', format(route));
    const onHash = () => {
      const r = parse(location.hash);
      if (r) setRoute(r);
    };
    window.addEventListener('hashchange', onHash);
    return () => window.removeEventListener('hashchange', onHash);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  const go = useCallback((next: Route) => {
    if (location.hash !== format(next)) history.pushState(null, '', format(next));
    setRoute(next);
  }, []);
  return [route, go];
}

/** Whether a CSS media query matches, kept up to date. */
export function useMedia(query: string): boolean {
  const [match, setMatch] = useState(() => matchMedia(query).matches);
  useEffect(() => {
    const m = matchMedia(query);
    const on = () => setMatch(m.matches);
    m.addEventListener('change', on);
    return () => m.removeEventListener('change', on);
  }, [query]);
  return match;
}

export const MOBILE = '(max-width: 760px)';
