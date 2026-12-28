import { useRef, useState } from 'react';
import {
  CheckCircle2,
  FolderOpen,
  Gamepad2,
  Play,
  SlidersHorizontal,
  X,
} from 'lucide-react';
import {
  ControlSituation,
  ControlSituationId,
  formatBytes,
  GRAPHICS_PRESETS,
  GraphicsPreset,
  FolderValidationResult,
  validateGameFileList,
} from '../data/originsProfile';
import { ControlIcon } from './ControlIcon';

interface LauncherViewProps {
  preset: GraphicsPreset;
  onSelectPreset: (preset: GraphicsPreset) => void;
  situations: ControlSituation[];
  activeSituationId: ControlSituationId;
  onSelectSituation: (id: ControlSituationId) => void;
  folderResult: FolderValidationResult | null;
  onFolderResult: (result: FolderValidationResult | null) => void;
  onOpenControlsEditor: () => void;
  onLaunchSession: () => void;
}

export function LauncherView({
  preset,
  onSelectPreset,
  situations,
  activeSituationId,
  onSelectSituation,
  folderResult,
  onFolderResult,
  onOpenControlsEditor,
  onLaunchSession,
}: LauncherViewProps) {
  const inputRef = useRef<HTMLInputElement | null>(null);
  const [showPerformance, setShowPerformance] = useState(false);

  const handleFolderPick = (event: React.ChangeEvent<HTMLInputElement>) => {
    const files = event.target.files;
    if (!files || files.length === 0) return;
    onFolderResult(validateGameFileList(files));
    event.target.value = '';
  };

  return (
    <div className="mx-auto flex w-full max-w-2xl flex-col items-center py-6">
      <div className="text-[11px] font-bold uppercase tracking-[0.18em] text-[#dd444b]">
        SiwaDroid
      </div>

      <img
        src="/siwadroid-launcher.webp"
        alt="SiwaDroid"
        className="mt-4 h-20 w-20 rounded-2xl border border-[#2b2e36] bg-[#11100d] object-cover shadow-lg shadow-black/50"
      />

      <h1 className="mt-4 text-center font-[var(--font-display)] text-4xl font-extrabold leading-[0.94] tracking-wide text-white sm:text-5xl">
        ASSASSIN&apos;S CREED
        <br />
        ORIGINS
      </h1>

      <p className="mt-2 text-center text-[11px] font-medium uppercase tracking-[0.14em] text-[#9196a0]">
        Dedicated Game Launcher
      </p>

      <input
        ref={inputRef}
        type="file"
        multiple
        className="hidden"
        onChange={handleFolderPick}
        {...({ webkitdirectory: '', directory: '' } as React.InputHTMLAttributes<HTMLInputElement>)}
      />

      {/* Game Installation */}
      <section className="mt-7 w-full rounded-[9px] border border-[#2b2e36] bg-[#13151a] p-4">
        <div className="flex items-center justify-between gap-2">
          <div className="text-[10px] font-bold uppercase tracking-[0.12em] text-[#dd444b]">
            Game Files
          </div>
          {folderResult?.valid && (
            <span className="inline-flex items-center gap-1 text-[11px] font-medium text-[#6ee7a0]">
              <CheckCircle2 className="h-3.5 w-3.5" />
              Ready
            </span>
          )}
        </div>

        <p className="mt-2 truncate font-mono text-xs text-white">
          {folderResult
            ? folderResult.executablePath || folderResult.folderName
            : 'No game folder selected'}
        </p>

        <p className="mt-1 text-xs leading-relaxed text-[#9196a0]">
          {folderResult
            ? folderResult.message
            : 'Choose your Assassin’s Creed Origins folder to verify ACOrigins.exe and game archives.'}
        </p>

        {folderResult && folderResult.forgeArchives.length > 0 && (
          <div className="mt-3 flex flex-wrap gap-1.5">
            {folderResult.forgeArchives.slice(0, 5).map((archive) => (
              <span
                key={archive.name}
                className="rounded border border-[#2b2e36] bg-[#0d0f13] px-2 py-0.5 font-mono text-[10px] text-[#cdd0d6] tabular-nums"
              >
                {archive.name} ({formatBytes(archive.size)})
              </span>
            ))}
          </div>
        )}
      </section>

      {/* Active Control Situation Quick Picker */}
      <section className="mt-3 w-full rounded-[9px] border border-[#2b2e36] bg-[#13151a] p-4">
        <div className="flex items-center justify-between gap-2">
          <div className="text-[10px] font-bold uppercase tracking-[0.12em] text-[#dd444b]">
            Control Layout
          </div>
          <span className="font-mono text-[11px] text-[#9196a0] tabular-nums">
            {preset.resolution.replace('x', ' × ')}
          </span>
        </div>

        <div className="mt-3 grid grid-cols-3 gap-2 sm:grid-cols-5">
          {situations.map((s) => {
            const active = s.id === activeSituationId;
            return (
              <button
                key={s.id}
                type="button"
                onClick={() => onSelectSituation(s.id)}
                className={
                  active
                    ? 'flex flex-col items-center gap-1.5 rounded-[8px] border border-[#dc484e] bg-[#1d1214] px-2 py-2.5 text-[11px] font-semibold text-white transition'
                    : 'flex flex-col items-center gap-1.5 rounded-[8px] border border-[#2b2e36] bg-[#0d0f13] px-2 py-2.5 text-[11px] font-medium text-[#9196a0] transition hover:border-[#3e424c] hover:text-white'
                }
              >
                <ControlIcon
                  icon={s.icon}
                  className={active ? 'h-4 w-4 text-[#dd444b]' : 'h-4 w-4'}
                />
                <span>{s.shortLabel}</span>
              </button>
            );
          })}
        </div>
      </section>

      {/* Select Game Folder */}
      <button
        type="button"
        onClick={() => inputRef.current?.click()}
        className="mt-3 inline-flex w-full items-center justify-center gap-2 rounded-[8px] border border-[#3e424c] bg-[#21242b] px-4 py-3 text-xs font-bold uppercase tracking-[0.08em] text-white transition hover:border-[#555b69] hover:bg-[#2a2e37]"
      >
        <FolderOpen className="h-4 w-4" />
        Select Game Folder
      </button>

      {/* Play Origins */}
      <button
        type="button"
        onClick={onLaunchSession}
        className="mt-3 inline-flex w-full items-center justify-center gap-2 rounded-[8px] border border-[#dc484e] bg-[#ae2b32] px-4 py-3.5 text-sm font-bold uppercase tracking-[0.08em] text-white shadow-md shadow-[#ae2b32]/25 transition hover:bg-[#c1333a]"
      >
        <Play className="h-4 w-4 fill-current" />
        Play Origins
      </button>

      {/* Performance & Touch Controls */}
      <div className="mt-2.5 grid w-full grid-cols-2 gap-2.5">
        <button
          type="button"
          onClick={() => setShowPerformance(true)}
          className="inline-flex items-center justify-center gap-2 rounded-[8px] border border-[#3e424c] bg-[#21242b] px-3 py-3 text-xs font-bold uppercase tracking-[0.06em] text-white transition hover:border-[#555b69] hover:bg-[#2a2e37]"
        >
          <SlidersHorizontal className="h-3.5 w-3.5" />
          Graphics
        </button>

        <button
          type="button"
          onClick={onOpenControlsEditor}
          className="inline-flex items-center justify-center gap-2 rounded-[8px] border border-[#3e424c] bg-[#21242b] px-3 py-3 text-xs font-bold uppercase tracking-[0.06em] text-white transition hover:border-[#555b69] hover:bg-[#2a2e37]"
        >
          <Gamepad2 className="h-3.5 w-3.5" />
          Customize Controls
        </button>
      </div>

      <p className="mt-5 max-w-md text-center text-[11px] leading-relaxed text-[#70757f]">
        Provide your own legally owned game files. No game data is included with SiwaDroid.
      </p>

      {/* Graphics Profile Modal */}
      {showPerformance && (
        <div
          className="fixed inset-0 z-30 flex items-center justify-center bg-black/75 p-4 backdrop-blur-xs"
          role="dialog"
          aria-modal="true"
          aria-label="Graphics profile"
        >
          <div className="w-full max-w-md rounded-[9px] border border-[#2b2e36] bg-[#13151a] p-5 shadow-2xl">
            <div className="flex items-center justify-between border-b border-[#2b2e36] pb-3">
              <div>
                <div className="text-[10px] font-bold uppercase tracking-[0.14em] text-[#dd444b]">
                  Display &amp; Scaling
                </div>
                <h3 className="mt-0.5 text-base font-bold text-white">Graphics Preset</h3>
              </div>
              <button
                type="button"
                onClick={() => setShowPerformance(false)}
                className="rounded p-1 text-[#9196a0] transition hover:bg-[#21242b] hover:text-white"
                aria-label="Close"
              >
                <X className="h-4 w-4" />
              </button>
            </div>

            <div className="mt-3 space-y-2">
              {GRAPHICS_PRESETS.map((option) => {
                const selected = option.id === preset.id;
                return (
                  <button
                    key={option.id}
                    type="button"
                    onClick={() => {
                      onSelectPreset(option);
                      setShowPerformance(false);
                    }}
                    className={
                      selected
                        ? 'flex w-full items-start justify-between rounded-[8px] border border-[#dc484e] bg-[#1d1214] p-3.5 text-left'
                        : 'flex w-full items-start justify-between rounded-[8px] border border-[#2b2e36] bg-[#0e1014] p-3.5 text-left transition hover:border-[#3e424c]'
                    }
                  >
                    <div>
                      <div className="text-sm font-semibold text-white">
                        {option.label} &nbsp;&bull;&nbsp;{' '}
                        <span className="font-mono text-xs tabular-nums">
                          {option.resolution.replace('x', ' × ')}
                        </span>
                      </div>
                      <div className="mt-0.5 text-xs text-[#9196a0]">{option.description}</div>
                    </div>
                    <span
                      className={
                        selected
                          ? 'mt-1 h-4 w-4 shrink-0 rounded-full border-4 border-[#dd444b] bg-white'
                          : 'mt-1 h-4 w-4 shrink-0 rounded-full border border-[#3e424c]'
                      }
                    />
                  </button>
                );
              })}
            </div>

            <div className="mt-4 flex justify-end">
              <button
                type="button"
                onClick={() => setShowPerformance(false)}
                className="rounded-[8px] border border-[#3e424c] bg-[#21242b] px-4 py-2 text-xs font-semibold text-white hover:bg-[#2a2e37]"
              >
                Done
              </button>
            </div>
          </div>
        </div>
      )}
    </div>
  );
}
