import { useEffect, useRef, useState } from 'react';
import {
  ArrowLeft,
  Check,
  Copy,
  Download,
  Gamepad2,
  Move,
  Plus,
  RotateCcw,
  Trash2,
} from 'lucide-react';
import {
  ALL_ICON_IDS,
  BINDING_OPTIONS,
  buildAllSituationsExportJson,
  buildWinlatorSituationJson,
  ControlElement,
  ControlSituation,
  ControlSituationId,
  DEFAULT_SITUATIONS,
  GraphicsPreset,
} from '../data/originsProfile';
import { ControlIcon } from './ControlIcon';

interface TouchControlsEditorProps {
  situations: ControlSituation[];
  activeSituationId: ControlSituationId;
  onSelectSituation: (id: ControlSituationId) => void;
  onUpdateSituation: (id: ControlSituationId, elements: ControlElement[]) => void;
  preset: GraphicsPreset;
  initialMode?: 'edit' | 'test';
  onBack: () => void;
}

interface GamepadSnapshot {
  id: string;
  lx: number;
  ly: number;
  rx: number;
  ry: number;
  lt: number;
  rt: number;
  buttons: string[];
}

function clamp(v: number, min: number, max: number) {
  if (!Number.isFinite(v)) return 0;
  return Math.max(min, Math.min(max, v));
}

function deadzoneAxis(raw: number) {
  return Math.abs(raw) < 0.12 ? 0 : clamp(raw, -1, 1);
}

const GAMEPAD_LABELS: Record<number, string> = {
  0: 'Select / Jump (A)',
  1: 'Back / Dodge (B)',
  2: 'Interact (X)',
  3: 'Special (Y)',
  4: 'Aim / Prev (L1)',
  5: 'Attack / Next (R1)',
  6: 'Shield / L2',
  7: 'Strike / R2',
  8: 'Map (SELECT)',
  9: 'Menu (START)',
  10: 'Sprint (L3)',
  11: 'Lock On (R3)',
  12: 'D-Pad Up',
  13: 'D-Pad Down',
  14: 'D-Pad Left',
  15: 'D-Pad Right',
};

export function TouchControlsEditor({
  situations,
  activeSituationId,
  onSelectSituation,
  onUpdateSituation,
  preset,
  initialMode = 'edit',
  onBack,
}: TouchControlsEditorProps) {
  const situationIndex = Math.max(
    0,
    situations.findIndex((s) => s.id === activeSituationId)
  );
  const situation = situations[situationIndex] ?? situations[0];
  const controls = situation.elements;

  const [mode, setMode] = useState<'edit' | 'test'>(initialMode);
  const [selectedId, setSelectedId] = useState<string>(controls[0]?.id ?? '');
  const [copied, setCopied] = useState(false);
  const [activeIds, setActiveIds] = useState<Record<string, boolean>>({});
  const [stickVec, setStickVec] = useState<{ x: number; y: number }>({ x: 0, y: 0 });
  const [eventLog, setEventLog] = useState<string[]>([]);
  const [gamepad, setGamepad] = useState<GamepadSnapshot | null>(null);
  const stageRef = useRef<HTMLDivElement | null>(null);
  const dragRef = useRef<{ id: string; type: ControlElement['type']; rect: DOMRect } | null>(null);

  const selected = controls.find((c) => c.id === selectedId) ?? controls[0] ?? null;

  useEffect(() => {
    setSelectedId(situation.elements[0]?.id ?? '');
    setActiveIds({});
    setStickVec({ x: 0, y: 0 });
  }, [activeSituationId, situation.elements.length]);

  useEffect(() => {
    let raf = 0;
    const poll = () => {
      const pads = navigator.getGamepads ? navigator.getGamepads() : [];
      const pad = Array.from(pads).find((p) => p && p.connected) ?? null;
      if (pad) {
        const pressed: string[] = [];
        pad.buttons.forEach((btn, idx) => {
          if (btn.pressed) pressed.push(GAMEPAD_LABELS[idx] ?? `BTN ${idx}`);
        });
        setGamepad({
          id: pad.id,
          lx: deadzoneAxis(pad.axes[0] ?? 0),
          ly: deadzoneAxis(pad.axes[1] ?? 0),
          rx: deadzoneAxis(pad.axes[2] ?? 0),
          ry: deadzoneAxis(pad.axes[3] ?? 0),
          lt: clamp(pad.buttons[6]?.value ?? 0, 0, 1),
          rt: clamp(pad.buttons[7]?.value ?? 0, 0, 1),
          buttons: pressed,
        });
      } else {
        setGamepad(null);
      }
      raf = requestAnimationFrame(poll);
    };
    raf = requestAnimationFrame(poll);
    return () => cancelAnimationFrame(raf);
  }, []);

  const pushLog = (entry: string) => {
    setEventLog((prev) => [entry, ...prev].slice(0, 6));
  };

  const updateSelected = (patch: Partial<ControlElement>) => {
    if (!selected) return;
    onUpdateSituation(
      situation.id,
      controls.map((c) => (c.id === selected.id ? { ...c, ...patch } : c))
    );
  };

  const handleAddButton = () => {
    const id = `custom_${Date.now()}`;
    const nextButton: ControlElement = {
      id,
      type: 'BUTTON',
      shape: 'CIRCLE',
      bindings: ['KEY_R', 'NONE', 'NONE', 'NONE'],
      scale: 0.78,
      opacity: 0.75,
      x: 0.5,
      y: 0.5,
      toggleSwitch: false,
      text: 'CUSTOM',
      icon: 'special',
    };
    onUpdateSituation(situation.id, [...controls, nextButton]);
    setSelectedId(id);
    setMode('edit');
  };

  const handleDeleteSelected = () => {
    if (!selected || controls.length <= 1) return;
    const next = controls.filter((c) => c.id !== selected.id);
    onUpdateSituation(situation.id, next);
    setSelectedId(next[0]?.id ?? '');
  };

  const handleResetSituation = () => {
    const def = DEFAULT_SITUATIONS.find((s) => s.id === situation.id);
    if (!def) return;
    onUpdateSituation(situation.id, def.elements);
    setSelectedId(def.elements[0]?.id ?? '');
  };

  const handleStagePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    const drag = dragRef.current;
    if (!drag) return;
    if (mode === 'edit') {
      const nx = clamp((e.clientX - drag.rect.left) / drag.rect.width, 0.05, 0.95);
      const ny = clamp((e.clientY - drag.rect.top) / drag.rect.height, 0.08, 0.92);
      onUpdateSituation(
        situation.id,
        controls.map((c) =>
          c.id === drag.id ? { ...c, x: Number(nx.toFixed(2)), y: Number(ny.toFixed(2)) } : c
        )
      );
    } else if (drag.type === 'STICK') {
      const ctrl = controls.find((c) => c.id === drag.id);
      if (!ctrl) return;
      const cx = drag.rect.left + ctrl.x * drag.rect.width;
      const cy = drag.rect.top + ctrl.y * drag.rect.height;
      const maxR = 46 * ctrl.scale;
      let dx = e.clientX - cx;
      let dy = e.clientY - cy;
      const len = Math.hypot(dx, dy);
      if (len > maxR && len > 0) {
        dx = (dx / len) * maxR;
        dy = (dy / len) * maxR;
      }
      const ox = clamp(dx / maxR, -1, 1);
      const oy = clamp(-dy / maxR, -1, 1);
      setStickVec({
        x: Math.abs(ox) < 0.08 ? 0 : Number(ox.toFixed(2)),
        y: Math.abs(oy) < 0.08 ? 0 : Number(oy.toFixed(2)),
      });
    }
  };

  const handleStagePointerUp = () => {
    const drag = dragRef.current;
    if (!drag) return;
    if (mode === 'test') {
      const ctrl = controls.find((c) => c.id === drag.id);
      if (ctrl?.toggleSwitch) {
        // leave toggled state intact until next tap
      } else {
        setActiveIds((prev) => ({ ...prev, [drag.id]: false }));
      }
      if (drag.type === 'STICK') {
        setStickVec({ x: 0, y: 0 });
        pushLog(`[${situation.shortLabel}] Stick reset (0.00, 0.00)`);
      } else if (ctrl && !ctrl.toggleSwitch) {
        pushLog(`[${situation.shortLabel}] ${ctrl.text} released (${ctrl.bindings[0]})`);
      }
    }
    dragRef.current = null;
  };

  const handleCopyJson = async () => {
    const json = JSON.stringify(buildWinlatorSituationJson(situation, situationIndex), null, 2);
    await navigator.clipboard.writeText(json);
    setCopied(true);
    setTimeout(() => setCopied(false), 1800);
  };

  const handleExportAll = () => {
    const json = JSON.stringify(buildAllSituationsExportJson(situations), null, 2);
    const blob = new Blob([json], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = url;
    link.download = 'siwadroid-origins-control-profiles.json';
    link.click();
    URL.revokeObjectURL(url);
  };

  return (
    <div className="space-y-4">
      {/* Top Action Bar */}
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div className="flex items-center gap-3">
          <button
            type="button"
            onClick={onBack}
            className="inline-flex items-center gap-1.5 rounded-[8px] border border-[#3e424c] bg-[#21242b] px-3 py-1.5 text-xs font-semibold text-white transition hover:bg-[#2a2e37]"
          >
            <ArrowLeft className="h-3.5 w-3.5" />
            Launcher
          </button>
          <div>
            <div className="text-[10px] font-bold uppercase tracking-[0.14em] text-[#dd444b]">
              Situational Controls
            </div>
            <h2 className="text-sm font-bold text-white">
              {situation.name} &nbsp;&bull;&nbsp;{' '}
              <span className="font-normal text-[#9196a0]">{situation.description}</span>
            </h2>
          </div>
        </div>

        <div className="flex flex-wrap items-center gap-2">
          <div className="flex rounded-[8px] border border-[#2b2e36] bg-[#13151a] p-0.5">
            <button
              type="button"
              onClick={() => setMode('edit')}
              className={
                mode === 'edit'
                  ? 'inline-flex items-center gap-1.5 rounded-[6px] bg-[#ae2b32] px-3 py-1 text-xs font-semibold text-white'
                  : 'inline-flex items-center gap-1.5 rounded-[6px] px-3 py-1 text-xs font-medium text-[#9196a0] hover:text-white'
              }
            >
              <Move className="h-3.5 w-3.5" />
              Edit
            </button>
            <button
              type="button"
              onClick={() => setMode('test')}
              className={
                mode === 'test'
                  ? 'inline-flex items-center gap-1.5 rounded-[6px] bg-[#ae2b32] px-3 py-1 text-xs font-semibold text-white'
                  : 'inline-flex items-center gap-1.5 rounded-[6px] px-3 py-1 text-xs font-medium text-[#9196a0] hover:text-white'
              }
            >
              <Gamepad2 className="h-3.5 w-3.5" />
              Play Test
            </button>
          </div>

          <button
            type="button"
            onClick={handleAddButton}
            className="inline-flex items-center gap-1.5 rounded-[8px] border border-[#3e424c] bg-[#21242b] px-2.5 py-1.5 text-xs font-medium text-white hover:bg-[#2a2e37]"
          >
            <Plus className="h-3.5 w-3.5" />
            Add
          </button>

          <button
            type="button"
            onClick={handleResetSituation}
            className="inline-flex items-center gap-1.5 rounded-[8px] border border-[#3e424c] bg-[#21242b] px-2.5 py-1.5 text-xs font-medium text-[#cdd0d6] hover:text-white"
            title="Reset active layout"
          >
            <RotateCcw className="h-3.5 w-3.5" />
            Reset
          </button>

          <button
            type="button"
            onClick={handleCopyJson}
            className="inline-flex items-center gap-1.5 rounded-[8px] border border-[#3e424c] bg-[#21242b] px-2.5 py-1.5 text-xs font-medium text-[#cdd0d6] hover:text-white"
          >
            {copied ? (
              <Check className="h-3.5 w-3.5 text-[#6ee7a0]" />
            ) : (
              <Copy className="h-3.5 w-3.5" />
            )}
            {copied ? 'Copied' : 'Copy'}
          </button>

          <button
            type="button"
            onClick={handleExportAll}
            className="inline-flex items-center gap-1.5 rounded-[8px] border border-[#dc484e] bg-[#ae2b32] px-3 py-1.5 text-xs font-semibold text-white hover:bg-[#c1333a]"
          >
            <Download className="h-3.5 w-3.5" />
            Export All
          </button>
        </div>
      </div>

      {/* Situation Profile Switcher */}
      <div className="flex flex-wrap gap-2">
        {situations.map((s) => {
          const active = s.id === situation.id;
          return (
            <button
              key={s.id}
              type="button"
              onClick={() => onSelectSituation(s.id)}
              className={
                active
                  ? 'inline-flex items-center gap-2 rounded-[8px] border border-[#dc484e] bg-[#1d1214] px-3.5 py-2 text-xs font-semibold text-white transition'
                  : 'inline-flex items-center gap-2 rounded-[8px] border border-[#2b2e36] bg-[#13151a] px-3.5 py-2 text-xs font-medium text-[#9196a0] transition hover:border-[#3e424c] hover:text-white'
              }
            >
              <ControlIcon
                icon={s.icon}
                className={active ? 'h-3.5 w-3.5 text-[#dd444b]' : 'h-3.5 w-3.5'}
              />
              {s.name}
              <span className="font-mono text-[10px] text-[#70757f] tabular-nums">
                {s.elements.length}
              </span>
            </button>
          );
        })}
      </div>

      {/* 16:9 Landscape Viewport (pure DOM/CSS) */}
      <div
        ref={stageRef}
        onPointerMove={handleStagePointerMove}
        onPointerUp={handleStagePointerUp}
        onPointerLeave={handleStagePointerUp}
        className="relative aspect-video w-full select-none overflow-hidden rounded-[9px] border border-[#2b2e36] bg-[#0c0e12]"
      >
        <div className="pointer-events-none absolute inset-0 bg-[radial-gradient(circle_at_50%_42%,rgba(174,43,50,0.10),transparent_62%)]" />
        <div className="pointer-events-none absolute inset-y-0 left-1/2 w-px bg-white/[0.04]" />
        <div className="pointer-events-none absolute inset-x-0 top-1/2 h-px bg-white/[0.04]" />

        <div className="pointer-events-none absolute left-3 top-2.5 flex items-center gap-2 rounded bg-black/55 px-2 py-1 font-mono text-[10px] uppercase tracking-[0.08em] text-[#cdd0d6]">
          <ControlIcon icon={situation.icon} className="h-3 w-3 text-[#dd444b]" />
          <span>{situation.name}</span>
          <span className="text-[#70757f]">|</span>
          <span className="text-[#9196a0]">{preset.resolution}</span>
        </div>

        {/* In-overlay quick situation switcher while testing */}
        {mode === 'test' && (
          <div className="absolute right-3 top-2.5 z-10 flex gap-1 rounded-lg border border-white/10 bg-black/65 p-1 backdrop-blur-xs">
            {situations.map((s) => (
              <button
                key={s.id}
                type="button"
                onClick={(e) => {
                  e.stopPropagation();
                  onSelectSituation(s.id);
                  pushLog(`Switched layout → ${s.name}`);
                }}
                title={`Switch to ${s.name}`}
                className={
                  s.id === situation.id
                    ? 'flex h-6 w-6 items-center justify-center rounded bg-[#ae2b32] text-white'
                    : 'flex h-6 w-6 items-center justify-center rounded text-[#9196a0] hover:bg-white/10 hover:text-white'
                }
              >
                <ControlIcon icon={s.icon} className="h-3.5 w-3.5" />
              </button>
            ))}
          </div>
        )}

        {controls.map((ctrl) => {
          const isSelected = selected?.id === ctrl.id && mode === 'edit';
          const isPressed = Boolean(activeIds[ctrl.id]);
          const isRect = ctrl.shape === 'ROUND_RECT';
          const baseSize = ctrl.type === 'STICK' || ctrl.type === 'TRACKPAD' ? 90 : 54;
          const width = isRect ? baseSize * 1.65 * ctrl.scale : baseSize * ctrl.scale;
          const height = isRect ? baseSize * 0.64 * ctrl.scale : baseSize * ctrl.scale;
          const showIcon = ctrl.icon !== 'none';

          return (
            <button
              key={ctrl.id}
              type="button"
              onPointerDown={(e) => {
                e.currentTarget.setPointerCapture(e.pointerId);
                setSelectedId(ctrl.id);
                const rect = stageRef.current?.getBoundingClientRect();
                if (rect) dragRef.current = { id: ctrl.id, type: ctrl.type, rect };
                if (mode === 'test') {
                  if (ctrl.toggleSwitch) {
                    setActiveIds((prev) => {
                      const next = !prev[ctrl.id];
                      pushLog(
                        `[${situation.shortLabel}] ${ctrl.text} ${next ? 'ON' : 'OFF'} (${ctrl.bindings[0]})`
                      );
                      return { ...prev, [ctrl.id]: next };
                    });
                  } else {
                    setActiveIds((prev) => ({ ...prev, [ctrl.id]: true }));
                    pushLog(`[${situation.shortLabel}] ${ctrl.text} pressed (${ctrl.bindings[0]})`);
                  }
                }
              }}
              style={{
                left: `${ctrl.x * 100}%`,
                top: `${ctrl.y * 100}%`,
                width: `${width}px`,
                height: `${height}px`,
                opacity: isPressed ? 1 : ctrl.opacity,
              }}
              className={[
                'absolute -translate-x-1/2 -translate-y-1/2 touch-none flex flex-col items-center justify-center border text-white transition-colors backdrop-blur-[2px]',
                isRect ? 'rounded-lg' : 'rounded-full',
                isSelected
                  ? 'border-[#dd444b] bg-[#ae2b32]/45 ring-2 ring-[#dd444b]/60'
                  : isPressed
                    ? 'border-[#dc484e] bg-[#ae2b32]/75 shadow-[0_0_16px_rgba(220,72,78,0.45)]'
                    : 'border-white/25 bg-[#1b222c]/65 hover:border-white/55',
                mode === 'edit' ? 'cursor-grab active:cursor-grabbing' : 'cursor-pointer',
              ].join(' ')}
            >
              {ctrl.type === 'STICK' ? (
                <span className="relative flex h-full w-full items-center justify-center">
                  <span className="h-[60%] w-[60%] rounded-full border border-white/20" />
                  <span
                    style={{
                      transform:
                        mode === 'test'
                          ? `translate(${stickVec.x * 26}px, ${-stickVec.y * 26}px)`
                          : undefined,
                    }}
                    className="absolute flex h-[40%] w-[40%] items-center justify-center rounded-full bg-white/85 text-[#0c0e12] shadow"
                  >
                    <ControlIcon icon={ctrl.icon} className="h-3.5 w-3.5" />
                  </span>
                  <span className="absolute -bottom-4 font-mono text-[9px] font-semibold tracking-wider text-[#cdd0d6]">
                    {ctrl.text}
                  </span>
                </span>
              ) : ctrl.type === 'TRACKPAD' ? (
                <span className="flex flex-col items-center justify-center gap-1">
                  <ControlIcon icon={ctrl.icon} className="h-5 w-5 text-white/80" />
                  <span className="text-[9px] font-bold uppercase tracking-wider text-white/75">
                    {ctrl.text}
                  </span>
                </span>
              ) : isRect ? (
                <span className="flex items-center gap-1.5 px-2">
                  {showIcon && <ControlIcon icon={ctrl.icon} className="h-3.5 w-3.5 shrink-0" />}
                  <span className="text-[10px] font-bold uppercase tracking-wider">
                    {ctrl.text}
                  </span>
                </span>
              ) : (
                <span className="flex flex-col items-center justify-center gap-0.5 px-1">
                  {showIcon && (
                    <ControlIcon
                      icon={ctrl.icon}
                      className={ctrl.scale >= 0.9 ? 'h-4.5 w-4.5' : 'h-4 w-4'}
                    />
                  )}
                  <span className="text-[8px] font-bold uppercase leading-none tracking-wide text-white/90">
                    {ctrl.text}
                  </span>
                </span>
              )}
            </button>
          );
        })}
      </div>

      {/* Bottom Inspector / Live Input Panel */}
      <div className="grid gap-4 lg:grid-cols-2">
        {mode === 'edit' && selected ? (
          <section className="rounded-[9px] border border-[#2b2e36] bg-[#13151a] p-4">
            <div className="flex items-center justify-between border-b border-[#2b2e36] pb-2.5">
              <div className="flex items-center gap-2">
                <ControlIcon icon={selected.icon} className="h-4 w-4 text-[#dd444b]" />
                <h3 className="text-xs font-bold uppercase tracking-[0.12em] text-white">
                  {selected.text}
                </h3>
              </div>
              <div className="flex items-center gap-2">
                <span className="font-mono text-[11px] text-[#9196a0] tabular-nums">
                  ({selected.x.toFixed(2)}, {selected.y.toFixed(2)})
                </span>
                {controls.length > 1 && (
                  <button
                    type="button"
                    onClick={handleDeleteSelected}
                    className="rounded p-1 text-[#9196a0] transition hover:bg-[#2a1517] hover:text-[#dd444b]"
                    title="Delete control"
                  >
                    <Trash2 className="h-3.5 w-3.5" />
                  </button>
                )}
              </div>
            </div>

            <div className="mt-3 grid gap-3 sm:grid-cols-2">
              <label className="block text-xs text-[#9196a0]">
                Label
                <input
                  type="text"
                  value={selected.text}
                  onChange={(e) => updateSelected({ text: e.target.value })}
                  className="mt-1 w-full rounded-[6px] border border-[#2b2e36] bg-[#0d0f13] px-2.5 py-1.5 text-xs text-white focus:border-[#dc484e] focus:outline-none"
                />
              </label>

              <label className="block text-xs text-[#9196a0]">
                Key / Mouse Binding
                <select
                  value={selected.bindings[0]}
                  onChange={(e) => {
                    const next: [string, string, string, string] = [...selected.bindings];
                    next[0] = e.target.value;
                    updateSelected({ bindings: next });
                  }}
                  className="mt-1 w-full rounded-[6px] border border-[#2b2e36] bg-[#0d0f13] px-2.5 py-1.5 font-mono text-xs text-white focus:border-[#dc484e] focus:outline-none"
                >
                  {BINDING_OPTIONS.map((b) => (
                    <option key={b} value={b}>
                      {b}
                    </option>
                  ))}
                </select>
              </label>

              <label className="block text-xs text-[#9196a0]">
                Scale{' '}
                <span className="font-mono text-white tabular-nums">
                  {selected.scale.toFixed(2)}
                </span>
                <input
                  type="range"
                  min={0.5}
                  max={1.6}
                  step={0.02}
                  value={selected.scale}
                  onChange={(e) => updateSelected({ scale: Number(e.target.value) })}
                  className="mt-1.5 w-full accent-[#dd444b]"
                />
              </label>

              <label className="block text-xs text-[#9196a0]">
                Opacity{' '}
                <span className="font-mono text-white tabular-nums">
                  {Math.round(selected.opacity * 100)}%
                </span>
                <input
                  type="range"
                  min={0.2}
                  max={1}
                  step={0.02}
                  value={selected.opacity}
                  onChange={(e) => updateSelected({ opacity: Number(e.target.value) })}
                  className="mt-1.5 w-full accent-[#dd444b]"
                />
              </label>

              <div className="flex items-center gap-2 sm:col-span-2">
                <button
                  type="button"
                  onClick={() => updateSelected({ shape: 'CIRCLE' })}
                  className={
                    selected.shape === 'CIRCLE'
                      ? 'rounded border border-[#dc484e] bg-[#1d1214] px-2.5 py-1 text-[11px] font-semibold text-white'
                      : 'rounded border border-[#2b2e36] bg-[#0d0f13] px-2.5 py-1 text-[11px] text-[#9196a0] hover:text-white'
                  }
                >
                  Circle
                </button>
                <button
                  type="button"
                  onClick={() => updateSelected({ shape: 'ROUND_RECT' })}
                  className={
                    selected.shape === 'ROUND_RECT'
                      ? 'rounded border border-[#dc484e] bg-[#1d1214] px-2.5 py-1 text-[11px] font-semibold text-white'
                      : 'rounded border border-[#2b2e36] bg-[#0d0f13] px-2.5 py-1 text-[11px] text-[#9196a0] hover:text-white'
                  }
                >
                  Pill / Rect
                </button>
                <label className="ml-auto flex cursor-pointer items-center gap-2 text-xs text-[#cdd0d6]">
                  <input
                    type="checkbox"
                    checked={selected.toggleSwitch}
                    onChange={(e) => updateSelected({ toggleSwitch: e.target.checked })}
                    className="accent-[#dd444b]"
                  />
                  Toggle button
                </label>
              </div>
            </div>

            <div className="mt-4 border-t border-[#2b2e36] pt-3">
              <div className="mb-2 text-[11px] font-medium text-[#9196a0]">Control Icon</div>
              <div className="grid grid-cols-8 gap-1.5 sm:grid-cols-10">
                {ALL_ICON_IDS.map((item) => {
                  const isCurrent = selected.icon === item.id;
                  return (
                    <button
                      key={item.id}
                      type="button"
                      title={item.label}
                      onClick={() => updateSelected({ icon: item.id })}
                      className={
                        isCurrent
                          ? 'flex h-8 w-full items-center justify-center rounded border border-[#dc484e] bg-[#ae2b32]/35 text-white'
                          : 'flex h-8 w-full items-center justify-center rounded border border-[#2b2e36] bg-[#0d0f13] text-[#9196a0] hover:border-[#3e424c] hover:text-white'
                      }
                    >
                      <ControlIcon icon={item.id} className="h-3.5 w-3.5" />
                    </button>
                  );
                })}
              </div>
            </div>
          </section>
        ) : (
          <section className="rounded-[9px] border border-[#2b2e36] bg-[#13151a] p-4">
            <h3 className="border-b border-[#2b2e36] pb-2.5 text-xs font-bold uppercase tracking-[0.12em] text-[#dd444b]">
              Touch Input Feedback
            </h3>
            <p className="mt-2 font-mono text-xs text-white tabular-nums">
              Active layout: {situation.name} &nbsp;|&nbsp; Stick: ({stickVec.x.toFixed(2)},{' '}
              {stickVec.y.toFixed(2)})
            </p>
            <div className="mt-2 space-y-1 font-mono text-[11px] text-[#9196a0]">
              {eventLog.length === 0 ? (
                <div>Tap controls above or switch situations using the icons in the top-right.</div>
              ) : (
                eventLog.map((line, i) => <div key={i}>{line}</div>)
              )}
            </div>
          </section>
        )}

        <section className="rounded-[9px] border border-[#2b2e36] bg-[#13151a] p-4">
          <div className="flex items-center justify-between border-b border-[#2b2e36] pb-2.5">
            <h3 className="text-xs font-bold uppercase tracking-[0.12em] text-[#dd444b]">
              Controller Support
            </h3>
            <span className="font-mono text-[10px] text-[#9196a0]">
              {gamepad ? 'Connected' : 'Ready'}
            </span>
          </div>
          {gamepad ? (
            <div className="mt-2.5 space-y-1.5 font-mono text-xs text-[#cdd0d6] tabular-nums">
              <div className="truncate text-[11px] text-[#9196a0]">{gamepad.id}</div>
              <div>
                Left: ({gamepad.lx.toFixed(2)}, {gamepad.ly.toFixed(2)}) &nbsp;|&nbsp; Right: (
                {gamepad.rx.toFixed(2)}, {gamepad.ry.toFixed(2)})
              </div>
              <div>
                L2: {gamepad.lt.toFixed(2)} &nbsp;|&nbsp; R2: {gamepad.rt.toFixed(2)}
              </div>
              <div className="text-white">
                Pressed: {gamepad.buttons.length > 0 ? gamepad.buttons.join(', ') : 'none'}
              </div>
            </div>
          ) : (
            <p className="mt-2.5 text-xs leading-relaxed text-[#9196a0]">
              Pair any Bluetooth or USB gamepad to use physical controls alongside your custom
              touch layouts for <span className="text-white">On Foot</span>,{' '}
              <span className="text-white">Combat</span>, <span className="text-white">Horse</span>,{' '}
              <span className="text-white">Stealth</span>, and{' '}
              <span className="text-white">Menu</span>.
            </p>
          )}
        </section>
      </div>
    </div>
  );
}
