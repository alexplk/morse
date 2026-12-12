import { useLayouts } from './layouts/store';
import { usePersisted } from './persist';
import { useEffect } from 'react';
import { format, MOBILE, useMedia, useRoute } from './route';
import { AnalyzerTool } from './tools/AnalyzerTool';
import { LayoutList, LayoutsTool } from './tools/LayoutsTool';

const TOOLS = [
  { id: 'layouts', name: 'Layouts', icon: '⌨' },
  { id: 'analyzer', name: 'Analyzer', icon: '∑' },
] as const;

type ToolId = (typeof TOOLS)[number]['id'];

export function App() {
  const [lastTool, setLastTool] = usePersisted<ToolId>('tool', 'layouts');
  const [lastLayout, setLastLayout] = usePersisted<string | null>('layouts.selected', null);
  const [route, go] = useRoute({ tool: lastTool, layout: lastTool === 'layouts' ? lastLayout : null });
  const mobile = useMedia(MOBILE);
  const store = useLayouts();
  // Phones get the layouts tool only: keying and the cheat sheet.
  const tool: ToolId = mobile || route.tool !== 'analyzer' ? 'layouts' : 'analyzer';
  const layoutId =
    store.entries.find((e) => e.layout.id === route.layout)?.layout.id ??
    store.entries.find((e) => e.layout.id === lastLayout)?.layout.id ??
    store.entries[0].layout.id;

  // Keep the URL in step with what is shown (unknown layout ids, analyzer links on a phone).
  useEffect(() => {
    const shown = format({ tool, layout: tool === 'layouts' ? layoutId : null });
    if (location.hash !== shown) history.replaceState(null, '', shown);
  }, [tool, layoutId, route]);

  const setTool = (t: ToolId) => {
    setLastTool(t);
    go({ tool: t, layout: t === 'layouts' ? layoutId : null });
  };
  const selectLayout = (id: string) => {
    setLastLayout(id);
    go({ tool: 'layouts', layout: id });
  };

  return (
    <div className="app">
      <nav className="sidebar">
        <div className="brand">
          <span className="brand-mark">·–</span>
          <span>Morse keypad R&amp;D</span>
        </div>
        {TOOLS.map((t) => (
          <button key={t.id} className={`nav-item tool${t.id === tool ? ' active' : ''}`} onClick={() => setTool(t.id)}>
            <span className="tool-icon">{t.icon}</span>
            <span>{t.name}</span>
          </button>
        ))}
        <LayoutList entries={store.entries} selectedId={tool === 'layouts' ? layoutId : null} onSelect={selectLayout} />
      </nav>
      {tool === 'layouts' ? (
        <LayoutsTool store={store} selectedId={layoutId} onSelect={selectLayout} />
      ) : (
        <AnalyzerTool store={store} />
      )}
    </div>
  );
}
