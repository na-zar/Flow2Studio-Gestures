export type ZoneCount = 1 | 2 | 3;
export type TouchConfig = {
  count: ZoneCount;
  b1: number;
  b2: number;
  actions: [number[], number[]];
};
// The complete existing touch vocabulary; IDs match resources/actions.js and
// firmware action_valid. The Preview never executes these actions.
const COMMON_ACTIONS = [
  [0, 'Unassigned'],
  [1, 'Volume up'],
  [2, 'Volume down'],
  [3, 'Toggle mute'],
  [4, 'Play / pause'],
  [5, 'Next track'],
  [6, 'Previous track'],
  [7, 'Scrolling'],
  [9, 'Screen brightness up'],
  [10, 'Screen brightness down'],
] as const;
function keyLabel(usage: number): string {
  if (usage >= 4 && usage <= 29) return String.fromCharCode(65 + usage - 4);
  if (usage >= 30 && usage <= 38) return String(usage - 29);
  if (usage === 39) return '0';
  if (usage >= 58 && usage <= 69) return `F${usage - 57}`;
  if (usage >= 104 && usage <= 115) return `F${usage - 91}`;
  const names: Record<number, string> = {
    40: 'Enter',
    41: 'Escape',
    42: 'Backspace',
    43: 'Tab',
    44: 'Space',
    45: 'Minus',
    46: 'Equal',
    47: 'Left bracket',
    48: 'Right bracket',
    49: 'Backslash',
    50: 'Non-US hash',
    51: 'Semicolon',
    52: 'Quote',
    53: 'Grave accent',
    54: 'Comma',
    55: 'Period',
    56: 'Slash',
    57: 'Caps Lock',
    70: 'Print Screen',
    71: 'Scroll Lock',
    72: 'Pause',
    73: 'Insert',
    74: 'Home',
    75: 'Page Up',
    76: 'Delete',
    77: 'End',
    78: 'Page Down',
    79: 'Right arrow',
    80: 'Left arrow',
    81: 'Down arrow',
    82: 'Up arrow',
    83: 'Num Lock',
    84: 'Keypad divide',
    85: 'Keypad multiply',
    86: 'Keypad minus',
    87: 'Keypad plus',
    88: 'Keypad Enter',
    98: 'Keypad 0',
    99: 'Keypad decimal',
    100: 'Non-US backslash',
    101: 'Application',
    102: 'Power',
    103: 'Keypad equal',
  };
  return usage >= 89 && usage <= 97 ? `Keypad ${usage - 88}` : names[usage];
}
type ActionItem = readonly [number, string];
export const ACTION_GROUPS: readonly (readonly [string, readonly ActionItem[]])[] = [
  ['Common actions', COMMON_ACTIONS],
  ['Keys', Array.from({ length: 112 }, (_, i) => [i + 68, keyLabel(i + 4)] as const)],
  [
    'Modifiers',
    [
      'Left Control',
      'Left Shift',
      'Left Option / Alt',
      'Left Command / Win',
      'Right Control',
      'Right Shift',
      'Right Option / Alt',
      'Right Command / Win',
    ].map((name, i) => [288 + i, name] as const),
  ],
  ['Macros', Array.from({ length: 16 }, (_, i) => [320 + i, `Macro ${i + 1}`] as const)],
  [
    'Touch profiles',
    ['1-zone profile', '2-zone profile', '3-zone profile', 'Next touch profile'].map(
      (name, i) => [336 + i, name] as const,
    ),
  ],
];
export const ACTIONS: readonly ActionItem[] = ACTION_GROUPS.flatMap(([, items]) => items);
export const PRESETS = {
  volume: { label: 'Volume', actions: [1, 0, 2] },
  scroll: { label: 'Scrolling', actions: [7, 0, 7] },
  brightness: { label: 'Screen brightness', actions: [9, 0, 10] },
  playback: { label: 'Playback', actions: [0, 4, 0] },
} as const;
export type Preset = keyof typeof PRESETS;
export const initialConfig = (): TouchConfig => ({
  count: 1,
  b1: 50,
  b2: 66,
  actions: [
    [1, 0, 2, 1, 0, 2, 1, 0, 2],
    [9, 0, 10, 9, 0, 10, 9, 0, 10],
  ],
});
// Avoid structuredClone (Safari 15.4+); all data is numeric and bounded.
export const cloneConfig = (c: TouchConfig): TouchConfig => ({
  count: c.count,
  b1: c.b1,
  b2: c.b2,
  actions: [[...c.actions[0]], [...c.actions[1]]],
});
function validBanks(
  value: unknown,
  length: number,
  stationary: readonly number[],
  stride: number,
): boolean {
  if (!Array.isArray(value) || value.length !== 2) return false;
  for (let bank = 0; bank < 2; bank++) {
    if (
      !Object.prototype.hasOwnProperty.call(value, bank) ||
      !Array.isArray(value[bank]) ||
      value[bank].length !== length
    )
      return false;
    for (let i = 0; i < length; i++) {
      if (!Object.prototype.hasOwnProperty.call(value[bank], i)) return false;
      const id: unknown = value[bank][i];
      if (
        !ACTIONS.some((action) => action[0] === id) ||
        (stationary.includes(i % stride) && id === 7)
      )
        return false;
    }
  }
  return true;
}
export function validConfig(value: unknown): value is TouchConfig {
  if (!value || typeof value !== 'object') return false;
  const c = value as TouchConfig;
  return (
    [1, 2, 3].includes(c.count) &&
    Number.isInteger(c.b1) &&
    Number.isInteger(c.b2) &&
    c.b1 >= 15 &&
    c.b1 <= 85 &&
    c.b2 >= 30 &&
    c.b2 <= 85 &&
    (c.count !== 3 || c.b2 >= c.b1 + 15) &&
    validBanks(c.actions, 9, [1], 3)
  );
}
// This fixture document is deliberately NOT the legacy native TouchConfig schema.
// Each bank contains six slots per zone: up, tap, down, long, alternate up/down.
export type GestureProfile = {
  count: ZoneCount;
  b1: number;
  b2: number;
  actions: [number[], number[]];
};
export type PreviewDocument = {
  kind: 'independent-gestures-preview-v1';
  activeProfile: ZoneCount;
  profiles: { 1: GestureProfile; 2: GestureProfile; 3: GestureProfile };
};
export const GESTURES = [
  'Swipe up',
  'Tap',
  'Swipe down',
  'Long press',
  'Alternate swipe up',
  'Alternate swipe down',
] as const;
export const initialDocument = (): PreviewDocument => ({
  kind: 'independent-gestures-preview-v1',
  activeProfile: 1,
  profiles: Object.fromEntries(
    ([1, 2, 3] as const).map((count) => [
      count,
      {
        count,
        b1: count === 3 ? 33 : 50,
        b2: 66,
        actions: [
          Array.from({ length: count }, () => [1, 0, 2, 0, 0, 0]).flat(),
          Array.from({ length: count }, () => [9, 0, 10, 0, 0, 0]).flat(),
        ],
      },
    ]),
  ) as PreviewDocument['profiles'],
});
export const cloneDocument = (c: PreviewDocument): PreviewDocument => ({
  kind: c.kind,
  activeProfile: c.activeProfile,
  profiles: {
    1: cloneConfig(c.profiles[1]),
    2: cloneConfig(c.profiles[2]),
    3: cloneConfig(c.profiles[3]),
  },
});
export const profileOf = (c: PreviewDocument) => c.profiles[c.activeProfile];
export const sameDocument = (a: PreviewDocument, b: PreviewDocument) =>
  JSON.stringify(a) === JSON.stringify(b);
export function validDocument(value: unknown): value is PreviewDocument {
  if (!value || typeof value !== 'object') return false;
  const d = value as PreviewDocument;
  if (
    d.kind !== 'independent-gestures-preview-v1' ||
    ![1, 2, 3].includes(d.activeProfile) ||
    !d.profiles
  )
    return false;
  return ([1, 2, 3] as const).every((count) => {
    const p = d.profiles[count];
    return (
      p &&
      p.count === count &&
      Number.isInteger(p.b1) &&
      Number.isInteger(p.b2) &&
      p.b1 >= 15 &&
      p.b1 <= 85 &&
      p.b2 >= 30 &&
      p.b2 <= 85 &&
      (count !== 3 || p.b2 >= p.b1 + 15) &&
      validBanks(p.actions, count * 6, [1, 3], 6)
    );
  });
}
export type Capability = { touch: boolean; freshness: 'fresh' | 'cached' | 'unknown' };
export type Device = { id: string; label: string; model: string; capability: Capability };
export const DEVICES: readonly Device[] = [
  {
    id: 'fixture-84',
    label: 'Flow 2 · 84 keys',
    model: '84-key fixture',
    capability: { touch: true, freshness: 'fresh' },
  },
  {
    id: 'fixture-other',
    label: 'Second keyboard · fixture',
    model: '84-key fixture B',
    capability: { touch: true, freshness: 'fresh' },
  },
  {
    id: 'fixture-unsupported',
    label: 'Unsupported keyboard · fixture',
    model: 'Unknown model',
    capability: { touch: false, freshness: 'fresh' },
  },
  {
    id: 'fixture-cached',
    label: 'Cached keyboard · fixture',
    model: '84-key cached fixture',
    capability: { touch: true, freshness: 'cached' },
  },
];
export type Scope = { device: string; epoch: number; revision: number };
export const sameScope = (a: Scope | null, b: Scope | null) =>
  !!a && !!b && a.device === b.device && a.epoch === b.epoch && a.revision === b.revision;
export type Phase =
  | 'idle'
  | 'draft'
  | 'applying'
  | 'queued'
  | 'confirmed'
  | 'error'
  | 'disconnected';
export type EditorState = {
  device: Device | null;
  connected: boolean;
  epoch: number;
  revision: number;
  draft: PreviewDocument;
  confirmed: PreviewDocument;
  phase: Phase;
  error: string | null;
};
export const dirty = (s: EditorState) => !sameDocument(s.draft, s.confirmed);
export const scopeOf = (s: EditorState): Scope | null =>
  s.device ? { device: s.device.id, epoch: s.epoch, revision: s.revision } : null;
export const editable = (s: EditorState) =>
  !!s.device?.capability.touch && s.device.capability.freshness === 'fresh';
export const canSave = (s: EditorState) =>
  editable(s) && s.connected && dirty(s) && s.phase !== 'applying' && s.phase !== 'queued';
export function phaseText(s: EditorState): string {
  if (!s.device) return 'Choose a fixture keyboard to begin.';
  if (!s.device.capability.touch) return 'Touch assignments unavailable for this fixture.';
  if (s.device.capability.freshness !== 'fresh')
    return 'Cached values only. Saving is unavailable until capabilities are refreshed.';
  switch (s.phase) {
    case 'draft':
      return 'Unsaved Preview changes · kept in memory.';
    case 'applying':
      return 'Applying in Preview · waiting for the fixture response.';
    case 'queued':
      return 'Queued in Preview · waiting for the fixture keyboard. No confirmation or verification.';
    case 'confirmed':
      return 'Confirmed in Preview · simulated response only. No keyboard verification.';
    case 'error':
      return `${s.error} Draft retained. Retry explicitly; the save outcome is unconfirmed.`;
    case 'disconnected':
      return 'Fixture disconnected · draft retained in memory. Reconnect to retry.';
    default:
      return 'Fixture defaults · no settings read from a keyboard.';
  }
}
