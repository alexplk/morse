import { useLayouts } from './layouts/store';
import { usePersisted } from './persist';
import { AnalyzerTool } from './tools/AnalyzerTool';
import { LayoutsTool } from './tools/LayoutsTool';

const TOOLS = [
  { id: 'layouts', name: 'Layouts', icon: '⌨' },
  { id: 'analyzer', name: 'Analyzer', icon: '∑' },
] as const;

type ToolId = (typeof TOOLS)[number]['id'];

export function App() {
  const [tool, setTool] = usePersisted<ToolId>('tool', 'layouts');
  const store = useLayouts();

  return (
    <div className="app">
      <nav className="sidebar sidebar-1">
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
      </nav>
      {tool === 'layouts' ? <LayoutsTool store={store} /> : <AnalyzerTool store={store} />}
    </div>
  );
}
