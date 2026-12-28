export type ControlElementType = 'STICK' | 'TRACKPAD' | 'BUTTON';
export type ControlShape = 'CIRCLE' | 'ROUND_RECT';

export type ControlSituationId = 'on_foot' | 'combat' | 'on_horse' | 'stealth' | 'menu';

export type ControlIconId =
  | 'none'
  | 'move'
  | 'camera'
  | 'sword'
  | 'heavy_sword'
  | 'shield'
  | 'crosshair'
  | 'parkour'
  | 'interact'
  | 'assassinate'
  | 'sprint'
  | 'crouch'
  | 'tool'
  | 'map'
  | 'menu'
  | 'mount'
  | 'whistle'
  | 'eagle'
  | 'dodge'
  | 'lock_on'
  | 'special'
  | 'compass'
  | 'dismount'
  | 'confirm'
  | 'back'
  | 'prev_tab'
  | 'next_tab'
  | 'zoom_in'
  | 'zoom_out'
  | 'pin'
  | 'close'
  | 'smoke';

export interface ControlElement {
  id: string;
  type: ControlElementType;
  shape: ControlShape;
  bindings: [string, string, string, string];
  scale: number;
  opacity: number;
  x: number;
  y: number;
  toggleSwitch: boolean;
  text: string;
  icon: ControlIconId;
}

export interface ControlSituation {
  id: ControlSituationId;
  name: string;
  shortLabel: string;
  description: string;
  icon: ControlIconId;
  cursorSpeed: number;
  elements: ControlElement[];
}

export interface GraphicsPreset {
  id: 'performance' | 'balanced' | 'higher';
  label: string;
  resolution: string;
  box64Preset: 'PERFORMANCE' | 'INTERMEDIATE' | 'CONSERVATIVE';
  description: string;
}

export const GRAPHICS_PRESETS: GraphicsPreset[] = [
  {
    id: 'performance',
    label: 'Performance',
    resolution: '854x480',
    box64Preset: 'PERFORMANCE',
    description: 'Smooth frame pacing at lower resolution',
  },
  {
    id: 'balanced',
    label: 'Balanced',
    resolution: '960x540',
    box64Preset: 'INTERMEDIATE',
    description: 'Recommended default 16:9 balance',
  },
  {
    id: 'higher',
    label: 'Higher detail',
    resolution: '1280x720',
    box64Preset: 'CONSERVATIVE',
    description: 'Crisper 720p visual clarity',
  },
];

export const DEFAULT_SITUATIONS: ControlSituation[] = [
  {
    id: 'on_foot',
    name: 'On Foot',
    shortLabel: 'On Foot',
    description: 'Exploration, climbing, and interaction',
    icon: 'sprint',
    cursorSpeed: 1.15,
    elements: [
      { id: 'move', type: 'STICK', shape: 'CIRCLE', bindings: ['KEY_W', 'KEY_D', 'KEY_S', 'KEY_A'], scale: 1.18, opacity: 0.72, x: 0.12, y: 0.74, toggleSwitch: false, text: 'MOVE', icon: 'move' },
      { id: 'camera', type: 'TRACKPAD', shape: 'CIRCLE', bindings: ['MOUSE_MOVE_UP', 'MOUSE_MOVE_RIGHT', 'MOUSE_MOVE_DOWN', 'MOUSE_MOVE_LEFT'], scale: 1.18, opacity: 0.65, x: 0.71, y: 0.71, toggleSwitch: false, text: 'LOOK', icon: 'camera' },
      { id: 'parkour', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_SPACE', 'NONE', 'NONE', 'NONE'], scale: 0.9, opacity: 0.76, x: 0.91, y: 0.61, toggleSwitch: false, text: 'CLIMB', icon: 'parkour' },
      { id: 'interact', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_E', 'NONE', 'NONE', 'NONE'], scale: 0.84, opacity: 0.74, x: 0.83, y: 0.84, toggleSwitch: false, text: 'USE', icon: 'interact' },
      { id: 'crouch', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_C', 'NONE', 'NONE', 'NONE'], scale: 0.78, opacity: 0.72, x: 0.92, y: 0.81, toggleSwitch: true, text: 'CROUCH', icon: 'crouch' },
      { id: 'sprint', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_SHIFT_L', 'NONE', 'NONE', 'NONE'], scale: 0.78, opacity: 0.72, x: 0.11, y: 0.45, toggleSwitch: true, text: 'SPRINT', icon: 'sprint' },
      { id: 'mount', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_Q', 'NONE', 'NONE', 'NONE'], scale: 0.74, opacity: 0.7, x: 0.24, y: 0.86, toggleSwitch: false, text: 'MOUNT', icon: 'mount' },
      { id: 'eagle', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_V', 'NONE', 'NONE', 'NONE'], scale: 0.74, opacity: 0.72, x: 0.92, y: 0.36, toggleSwitch: false, text: 'SENU', icon: 'eagle' },
      { id: 'aim', type: 'BUTTON', shape: 'CIRCLE', bindings: ['MOUSE_RIGHT_BUTTON', 'NONE', 'NONE', 'NONE'], scale: 0.76, opacity: 0.72, x: 0.8, y: 0.5, toggleSwitch: false, text: 'BOW', icon: 'crosshair' },
      { id: 'map', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_TAB', 'NONE', 'NONE', 'NONE'], scale: 0.68, opacity: 0.7, x: 0.5, y: 0.1, toggleSwitch: false, text: 'MAP', icon: 'map' },
      { id: 'menu', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_ESC', 'NONE', 'NONE', 'NONE'], scale: 0.68, opacity: 0.7, x: 0.1, y: 0.1, toggleSwitch: false, text: 'MENU', icon: 'menu' },
    ],
  },
  {
    id: 'combat',
    name: 'Combat',
    shortLabel: 'Combat',
    description: 'Light/heavy attacks, parry, dodge, lock-on',
    icon: 'sword',
    cursorSpeed: 1.25,
    elements: [
      { id: 'move', type: 'STICK', shape: 'CIRCLE', bindings: ['KEY_W', 'KEY_D', 'KEY_S', 'KEY_A'], scale: 1.18, opacity: 0.72, x: 0.12, y: 0.74, toggleSwitch: false, text: 'MOVE', icon: 'move' },
      { id: 'camera', type: 'TRACKPAD', shape: 'CIRCLE', bindings: ['MOUSE_MOVE_UP', 'MOUSE_MOVE_RIGHT', 'MOUSE_MOVE_DOWN', 'MOUSE_MOVE_LEFT'], scale: 1.08, opacity: 0.6, x: 0.62, y: 0.73, toggleSwitch: false, text: 'LOOK', icon: 'camera' },
      { id: 'light_atk', type: 'BUTTON', shape: 'CIRCLE', bindings: ['MOUSE_LEFT_BUTTON', 'NONE', 'NONE', 'NONE'], scale: 1.0, opacity: 0.84, x: 0.9, y: 0.72, toggleSwitch: false, text: 'ATTACK', icon: 'sword' },
      { id: 'heavy_atk', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_SHIFT_L', 'NONE', 'NONE', 'NONE'], scale: 0.86, opacity: 0.78, x: 0.8, y: 0.53, toggleSwitch: false, text: 'HEAVY', icon: 'heavy_sword' },
      { id: 'dodge', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_SPACE', 'NONE', 'NONE', 'NONE'], scale: 0.88, opacity: 0.8, x: 0.76, y: 0.85, toggleSwitch: false, text: 'DODGE', icon: 'dodge' },
      { id: 'shield', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_Q', 'NONE', 'NONE', 'NONE'], scale: 0.84, opacity: 0.78, x: 0.13, y: 0.44, toggleSwitch: false, text: 'SHIELD', icon: 'shield' },
      { id: 'parry', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_E', 'NONE', 'NONE', 'NONE'], scale: 0.82, opacity: 0.76, x: 0.25, y: 0.51, toggleSwitch: false, text: 'PARRY', icon: 'shield' },
      { id: 'special', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_R', 'NONE', 'NONE', 'NONE'], scale: 0.8, opacity: 0.78, x: 0.91, y: 0.47, toggleSwitch: false, text: 'OVERPWR', icon: 'special' },
      { id: 'lock_on', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_F', 'NONE', 'NONE', 'NONE'], scale: 0.74, opacity: 0.72, x: 0.69, y: 0.47, toggleSwitch: true, text: 'LOCK', icon: 'lock_on' },
      { id: 'aim', type: 'BUTTON', shape: 'CIRCLE', bindings: ['MOUSE_RIGHT_BUTTON', 'NONE', 'NONE', 'NONE'], scale: 0.76, opacity: 0.74, x: 0.91, y: 0.28, toggleSwitch: false, text: 'BOW', icon: 'crosshair' },
      { id: 'menu', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_ESC', 'NONE', 'NONE', 'NONE'], scale: 0.66, opacity: 0.68, x: 0.1, y: 0.1, toggleSwitch: false, text: 'MENU', icon: 'menu' },
    ],
  },
  {
    id: 'on_horse',
    name: 'On Horse',
    shortLabel: 'Horse',
    description: 'Steering, gallop, follow road, mounted bow',
    icon: 'mount',
    cursorSpeed: 1.15,
    elements: [
      { id: 'steer', type: 'STICK', shape: 'CIRCLE', bindings: ['KEY_W', 'KEY_D', 'KEY_S', 'KEY_A'], scale: 1.2, opacity: 0.74, x: 0.13, y: 0.74, toggleSwitch: false, text: 'STEER', icon: 'move' },
      { id: 'camera', type: 'TRACKPAD', shape: 'CIRCLE', bindings: ['MOUSE_MOVE_UP', 'MOUSE_MOVE_RIGHT', 'MOUSE_MOVE_DOWN', 'MOUSE_MOVE_LEFT'], scale: 1.16, opacity: 0.65, x: 0.7, y: 0.72, toggleSwitch: false, text: 'LOOK', icon: 'camera' },
      { id: 'gallop', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_SHIFT_L', 'NONE', 'NONE', 'NONE'], scale: 0.94, opacity: 0.8, x: 0.9, y: 0.72, toggleSwitch: false, text: 'GALLOP', icon: 'sprint' },
      { id: 'dismount', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_E', 'NONE', 'NONE', 'NONE'], scale: 0.82, opacity: 0.74, x: 0.83, y: 0.88, toggleSwitch: false, text: 'DISMOUNT', icon: 'dismount' },
      { id: 'follow_road', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_F', 'NONE', 'NONE', 'NONE'], scale: 0.78, opacity: 0.74, x: 0.12, y: 0.44, toggleSwitch: true, text: 'AUTO', icon: 'compass' },
      { id: 'aim_bow', type: 'BUTTON', shape: 'CIRCLE', bindings: ['MOUSE_RIGHT_BUTTON', 'NONE', 'NONE', 'NONE'], scale: 0.84, opacity: 0.76, x: 0.89, y: 0.49, toggleSwitch: false, text: 'AIM', icon: 'crosshair' },
      { id: 'shoot', type: 'BUTTON', shape: 'CIRCLE', bindings: ['MOUSE_LEFT_BUTTON', 'NONE', 'NONE', 'NONE'], scale: 0.82, opacity: 0.78, x: 0.77, y: 0.51, toggleSwitch: false, text: 'STRIKE', icon: 'sword' },
      { id: 'eagle', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_V', 'NONE', 'NONE', 'NONE'], scale: 0.72, opacity: 0.7, x: 0.91, y: 0.28, toggleSwitch: false, text: 'SENU', icon: 'eagle' },
      { id: 'map', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_TAB', 'NONE', 'NONE', 'NONE'], scale: 0.68, opacity: 0.7, x: 0.5, y: 0.1, toggleSwitch: false, text: 'MAP', icon: 'map' },
      { id: 'menu', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_ESC', 'NONE', 'NONE', 'NONE'], scale: 0.68, opacity: 0.7, x: 0.1, y: 0.1, toggleSwitch: false, text: 'MENU', icon: 'menu' },
    ],
  },
  {
    id: 'stealth',
    name: 'Stealth',
    shortLabel: 'Stealth',
    description: 'Assassinate, whistle lure, smoke bomb, Senu',
    icon: 'assassinate',
    cursorSpeed: 1.05,
    elements: [
      { id: 'move', type: 'STICK', shape: 'CIRCLE', bindings: ['KEY_W', 'KEY_D', 'KEY_S', 'KEY_A'], scale: 1.18, opacity: 0.64, x: 0.12, y: 0.74, toggleSwitch: false, text: 'SNEAK', icon: 'crouch' },
      { id: 'camera', type: 'TRACKPAD', shape: 'CIRCLE', bindings: ['MOUSE_MOVE_UP', 'MOUSE_MOVE_RIGHT', 'MOUSE_MOVE_DOWN', 'MOUSE_MOVE_LEFT'], scale: 1.18, opacity: 0.58, x: 0.7, y: 0.72, toggleSwitch: false, text: 'LOOK', icon: 'camera' },
      { id: 'assassinate', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_F', 'NONE', 'NONE', 'NONE'], scale: 0.98, opacity: 0.84, x: 0.9, y: 0.72, toggleSwitch: false, text: 'STRIKE', icon: 'assassinate' },
      { id: 'whistle', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_Q', 'NONE', 'NONE', 'NONE'], scale: 0.82, opacity: 0.74, x: 0.12, y: 0.45, toggleSwitch: false, text: 'WHISTLE', icon: 'whistle' },
      { id: 'smoke', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_G', 'NONE', 'NONE', 'NONE'], scale: 0.8, opacity: 0.74, x: 0.82, y: 0.51, toggleSwitch: false, text: 'TOOL', icon: 'smoke' },
      { id: 'climb', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_SPACE', 'NONE', 'NONE', 'NONE'], scale: 0.82, opacity: 0.72, x: 0.92, y: 0.5, toggleSwitch: false, text: 'CLIMB', icon: 'parkour' },
      { id: 'aim', type: 'BUTTON', shape: 'CIRCLE', bindings: ['MOUSE_RIGHT_BUTTON', 'NONE', 'NONE', 'NONE'], scale: 0.78, opacity: 0.74, x: 0.76, y: 0.86, toggleSwitch: false, text: 'BOW', icon: 'crosshair' },
      { id: 'eagle', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_V', 'NONE', 'NONE', 'NONE'], scale: 0.76, opacity: 0.74, x: 0.91, y: 0.28, toggleSwitch: false, text: 'SENU', icon: 'eagle' },
      { id: 'interact', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_E', 'NONE', 'NONE', 'NONE'], scale: 0.74, opacity: 0.7, x: 0.61, y: 0.86, toggleSwitch: false, text: 'LOOT', icon: 'interact' },
      { id: 'menu', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_ESC', 'NONE', 'NONE', 'NONE'], scale: 0.68, opacity: 0.68, x: 0.1, y: 0.1, toggleSwitch: false, text: 'MENU', icon: 'menu' },
    ],
  },
  {
    id: 'menu',
    name: 'Menu & Map',
    shortLabel: 'Menu',
    description: 'Inventory, map pan/zoom, confirm & back',
    icon: 'map',
    cursorSpeed: 1.35,
    elements: [
      { id: 'nav', type: 'STICK', shape: 'CIRCLE', bindings: ['KEY_W', 'KEY_D', 'KEY_S', 'KEY_A'], scale: 1.16, opacity: 0.74, x: 0.14, y: 0.68, toggleSwitch: false, text: 'NAV', icon: 'move' },
      { id: 'cursor', type: 'TRACKPAD', shape: 'CIRCLE', bindings: ['MOUSE_MOVE_UP', 'MOUSE_MOVE_RIGHT', 'MOUSE_MOVE_DOWN', 'MOUSE_MOVE_LEFT'], scale: 1.24, opacity: 0.7, x: 0.56, y: 0.63, toggleSwitch: false, text: 'CURSOR', icon: 'camera' },
      { id: 'confirm', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_SPACE', 'NONE', 'NONE', 'NONE'], scale: 0.94, opacity: 0.82, x: 0.88, y: 0.68, toggleSwitch: false, text: 'SELECT', icon: 'confirm' },
      { id: 'back', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_ESC', 'NONE', 'NONE', 'NONE'], scale: 0.84, opacity: 0.76, x: 0.79, y: 0.84, toggleSwitch: false, text: 'BACK', icon: 'back' },
      { id: 'prev_tab', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_Q', 'NONE', 'NONE', 'NONE'], scale: 0.72, opacity: 0.76, x: 0.24, y: 0.12, toggleSwitch: false, text: 'PREV', icon: 'prev_tab' },
      { id: 'next_tab', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_E', 'NONE', 'NONE', 'NONE'], scale: 0.72, opacity: 0.76, x: 0.76, y: 0.12, toggleSwitch: false, text: 'NEXT', icon: 'next_tab' },
      { id: 'zoom_in', type: 'BUTTON', shape: 'CIRCLE', bindings: ['MOUSE_SCROLL_UP', 'NONE', 'NONE', 'NONE'], scale: 0.76, opacity: 0.74, x: 0.9, y: 0.34, toggleSwitch: false, text: 'ZOOM +', icon: 'zoom_in' },
      { id: 'zoom_out', type: 'BUTTON', shape: 'CIRCLE', bindings: ['MOUSE_SCROLL_DOWN', 'NONE', 'NONE', 'NONE'], scale: 0.76, opacity: 0.74, x: 0.9, y: 0.5, toggleSwitch: false, text: 'ZOOM -', icon: 'zoom_out' },
      { id: 'mark', type: 'BUTTON', shape: 'CIRCLE', bindings: ['KEY_F', 'NONE', 'NONE', 'NONE'], scale: 0.74, opacity: 0.74, x: 0.78, y: 0.5, toggleSwitch: false, text: 'MARK', icon: 'pin' },
      { id: 'close', type: 'BUTTON', shape: 'ROUND_RECT', bindings: ['KEY_TAB', 'NONE', 'NONE', 'NONE'], scale: 0.68, opacity: 0.74, x: 0.5, y: 0.12, toggleSwitch: false, text: 'CLOSE', icon: 'close' },
    ],
  },
];

export const ALL_ICON_IDS: { id: ControlIconId; label: string }[] = [
  { id: 'sword', label: 'Sword' },
  { id: 'heavy_sword', label: 'Heavy' },
  { id: 'shield', label: 'Shield' },
  { id: 'crosshair', label: 'Aim' },
  { id: 'assassinate', label: 'Strike' },
  { id: 'dodge', label: 'Dodge' },
  { id: 'special', label: 'Power' },
  { id: 'lock_on', label: 'Lock' },
  { id: 'parkour', label: 'Climb' },
  { id: 'sprint', label: 'Sprint' },
  { id: 'crouch', label: 'Crouch' },
  { id: 'interact', label: 'Use' },
  { id: 'mount', label: 'Horse' },
  { id: 'dismount', label: 'Dismount' },
  { id: 'compass', label: 'Auto' },
  { id: 'eagle', label: 'Eagle' },
  { id: 'whistle', label: 'Whistle' },
  { id: 'smoke', label: 'Smoke' },
  { id: 'tool', label: 'Tool' },
  { id: 'map', label: 'Map' },
  { id: 'pin', label: 'Pin' },
  { id: 'menu', label: 'Menu' },
  { id: 'confirm', label: 'Select' },
  { id: 'back', label: 'Back' },
  { id: 'prev_tab', label: 'Prev' },
  { id: 'next_tab', label: 'Next' },
  { id: 'zoom_in', label: 'Zoom+' },
  { id: 'zoom_out', label: 'Zoom-' },
  { id: 'close', label: 'Close' },
  { id: 'move', label: 'Stick' },
  { id: 'camera', label: 'Look' },
  { id: 'none', label: 'Text only' },
];

export const BINDING_OPTIONS = [
  'NONE',
  'KEY_W',
  'KEY_A',
  'KEY_S',
  'KEY_D',
  'KEY_E',
  'KEY_F',
  'KEY_G',
  'KEY_Q',
  'KEY_R',
  'KEY_C',
  'KEY_V',
  'KEY_SPACE',
  'KEY_SHIFT_L',
  'KEY_CTRL_L',
  'KEY_TAB',
  'KEY_ESC',
  'MOUSE_LEFT_BUTTON',
  'MOUSE_RIGHT_BUTTON',
  'MOUSE_SCROLL_UP',
  'MOUSE_SCROLL_DOWN',
  'MOUSE_MOVE_UP',
  'MOUSE_MOVE_DOWN',
  'MOUSE_MOVE_LEFT',
  'MOUSE_MOVE_RIGHT',
];

export interface FolderValidationResult {
  folderName: string;
  totalFiles: number;
  executableFound: boolean;
  executablePath: string | null;
  forgeArchives: { name: string; size: number }[];
  valid: boolean;
  message: string;
}

export function validateGameFileList(files: FileList): FolderValidationResult {
  const list = Array.from(files);
  const firstRel = (list[0] as File & { webkitRelativePath?: string })?.webkitRelativePath || '';
  const folderName = firstRel.includes('/') ? firstRel.split('/')[0] : 'Selected folder';

  let executablePath: string | null = null;
  const forgeArchives: { name: string; size: number }[] = [];

  for (const file of list) {
    const rel = (file as File & { webkitRelativePath?: string }).webkitRelativePath || file.name;
    const base = file.name.toLowerCase();
    if (base === 'acorigins.exe' && !executablePath) {
      executablePath = rel;
    }
    if (base.startsWith('datapc') && base.endsWith('.forge')) {
      forgeArchives.push({ name: file.name, size: file.size });
    }
  }

  const nonEmptyForges = forgeArchives.filter((a) => a.size > 0);
  const executableFound = executablePath !== null;
  const valid = executableFound && nonEmptyForges.length > 0;

  let message = 'ACOrigins.exe not found. Select the game installation folder.';
  if (valid) {
    message = `Ready — ACOrigins.exe and ${nonEmptyForges.length} game archive${
      nonEmptyForges.length === 1 ? '' : 's'
    } detected.`;
  } else if (executableFound) {
    message = 'ACOrigins.exe found, but DataPC*.forge game archives are missing or empty.';
  }

  return {
    folderName,
    totalFiles: list.length,
    executableFound,
    executablePath,
    forgeArchives: forgeArchives.slice(0, 20),
    valid,
    message,
  };
}

export function formatBytes(bytes: number): string {
  if (bytes < 1024) return `${bytes} B`;
  const units = ['KB', 'MB', 'GB'];
  let val = bytes / 1024;
  let unit = 0;
  while (val >= 1024 && unit < units.length - 1) {
    val /= 1024;
    unit++;
  }
  return `${val.toFixed(val >= 10 ? 0 : 1)} ${units[unit]}`;
}

export function buildWinlatorSituationJson(situation: ControlSituation, index: number) {
  return {
    id: index + 1,
    name: `Assassin's Creed Origins - ${situation.name}`,
    cursorSpeed: situation.cursorSpeed,
    elements: situation.elements.map(({ id: _id, icon, ...rest }) => ({
      ...rest,
      iconId: ALL_ICON_IDS.findIndex((i) => i.id === icon) + 1,
    })),
  };
}

export function buildAllSituationsExportJson(situations: ControlSituation[]) {
  return {
    app: 'SiwaDroid',
    game: "Assassin's Creed Origins",
    schema: 'situational-controls-v1',
    profiles: situations.map((s, idx) => ({
      situation: s.id,
      ...buildWinlatorSituationJson(s, idx),
    })),
  };
}

export function buildContainerJson(preset: GraphicsPreset) {
  return {
    name: "SiwaDroid - Assassin's Creed Origins",
    screenSize: preset.resolution,
    graphicsDriver: 'Vortek 3.0',
    dxwrapper: 'DXVK 2.4.1',
    box64Preset: preset.box64Preset,
    hudMode: 'FULL',
    extraData: {
      controlsProfile: '1',
    },
  };
}
