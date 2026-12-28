import { useEffect, useState } from 'react';
import { Gamepad2, Play } from 'lucide-react';
import {
  ControlElement,
  ControlSituation,
  ControlSituationId,
  DEFAULT_SITUATIONS,
  FolderValidationResult,
  GRAPHICS_PRESETS,
  GraphicsPreset,
} from './data/originsProfile';
import { LauncherView } from './components/LauncherView';
import { TouchControlsEditor } from './components/TouchControlsEditor';

type ViewId = 'launcher' | 'controls';

const PRESET_STORAGE_KEY = 'siwadroid_graphics_preset_id';
const SITUATIONS_STORAGE_KEY = 'siwadroid_situations_v1';

function loadPreset(): GraphicsPreset {
  try {
    const saved = localStorage.getItem(PRESET_STORAGE_KEY);
    return GRAPHICS_PRESETS.find((p) => p.id === saved) ?? GRAPHICS_PRESETS[1];
  } catch {
    return GRAPHICS_PRESETS[1];
  }
}

function loadSituations(): ControlSituation[] {
  try {
    const raw = localStorage.getItem(SITUATIONS_STORAGE_KEY);
    if (!raw) return DEFAULT_SITUATIONS;
    const parsed = JSON.parse(raw);
    return Array.isArray(parsed) && parsed.length === DEFAULT_SITUATIONS.length
      ? parsed
      : DEFAULT_SITUATIONS;
  } catch {
    return DEFAULT_SITUATIONS;
  }
}

export function App() {
  const [view, setView] = useState<ViewId>('launcher');
  const [controlsInitialMode, setControlsInitialMode] = useState<'edit' | 'test'>('edit');
  const [preset, setPreset] = useState<GraphicsPreset>(loadPreset);
  const [situations, setSituations] = useState<ControlSituation[]>(loadSituations);
  const [activeSituationId, setActiveSituationId] = useState<ControlSituationId>('on_foot');
  const [folderResult, setFolderResult] = useState<FolderValidationResult | null>(null);

  useEffect(() => {
    try {
      localStorage.setItem(PRESET_STORAGE_KEY, preset.id);
    } catch {
      // ignore storage errors
    }
  }, [preset]);

  useEffect(() => {
    try {
      localStorage.setItem(SITUATIONS_STORAGE_KEY, JSON.stringify(situations));
    } catch {
      // ignore storage errors
    }
  }, [situations]);

  const handleUpdateSituation = (id: ControlSituationId, elements: ControlElement[]) => {
    setSituations((prev) => prev.map((s) => (s.id === id ? { ...s, elements } : s)));
  };

  return (
    <div className="min-h-screen bg-[#08090c] text-[#cdd0d6]">
      <header className="sticky top-0 z-20 border-b border-[#2b2e36] bg-[#08090c]/95 backdrop-blur">
        <div className="mx-auto flex max-w-6xl items-center justify-between gap-4 px-5 py-3.5">
          <button
            type="button"
            onClick={() => setView('launcher')}
            className="flex items-center gap-3 text-left"
          >
            <img
              src="/siwadroid-launcher.webp"
              alt="SiwaDroid"
              className="h-9 w-9 rounded-lg border border-[#2b2e36] bg-[#11100d] object-cover"
            />
            <div>
              <div className="text-[10px] font-bold uppercase tracking-[0.16em] text-[#dd444b]">
                SiwaDroid
              </div>
              <div className="font-[var(--font-display)] text-xl font-bold leading-none tracking-wide text-white">
                ORIGINS
              </div>
            </div>
          </button>

          <nav className="flex gap-1.5" aria-label="Navigation">
            <button
              type="button"
              onClick={() => setView('launcher')}
              className={
                view === 'launcher'
                  ? 'inline-flex items-center gap-1.5 rounded-lg border border-[#dc484e] bg-[#ae2b32] px-3.5 py-1.5 text-xs font-semibold text-white transition'
                  : 'inline-flex items-center gap-1.5 rounded-lg border border-[#2b2e36] bg-[#13151a] px-3.5 py-1.5 text-xs font-medium text-[#9196a0] transition hover:border-[#3e424c] hover:text-white'
              }
            >
              <Play className="h-3.5 w-3.5" />
              Launcher
            </button>

            <button
              type="button"
              onClick={() => {
                setControlsInitialMode('edit');
                setView('controls');
              }}
              className={
                view === 'controls'
                  ? 'inline-flex items-center gap-1.5 rounded-lg border border-[#dc484e] bg-[#ae2b32] px-3.5 py-1.5 text-xs font-semibold text-white transition'
                  : 'inline-flex items-center gap-1.5 rounded-lg border border-[#2b2e36] bg-[#13151a] px-3.5 py-1.5 text-xs font-medium text-[#9196a0] transition hover:border-[#3e424c] hover:text-white'
              }
            >
              <Gamepad2 className="h-3.5 w-3.5" />
              Controls
            </button>
          </nav>
        </div>
      </header>

      <main className="mx-auto max-w-6xl px-5 py-6">
        {view === 'launcher' ? (
          <LauncherView
            preset={preset}
            onSelectPreset={setPreset}
            situations={situations}
            activeSituationId={activeSituationId}
            onSelectSituation={setActiveSituationId}
            folderResult={folderResult}
            onFolderResult={setFolderResult}
            onOpenControlsEditor={() => {
              setControlsInitialMode('edit');
              setView('controls');
            }}
            onLaunchSession={() => {
              setControlsInitialMode('test');
              setView('controls');
            }}
          />
        ) : (
          <TouchControlsEditor
            key={controlsInitialMode}
            situations={situations}
            activeSituationId={activeSituationId}
            onSelectSituation={setActiveSituationId}
            onUpdateSituation={handleUpdateSituation}
            preset={preset}
            initialMode={controlsInitialMode}
            onBack={() => setView('launcher')}
          />
        )}
      </main>
    </div>
  );
}
export default App;
