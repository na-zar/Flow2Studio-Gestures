import type { FixtureDisconnect, FixtureTransport, Request } from './adapter.js';
import { cloneConfig, cloneDocument, initialConfig } from './model.js';

export const SCENARIOS = ['confirmed', 'queued', 'error', 'timeout', 'disconnect'] as const;
export type Scenario = (typeof SCENARIOS)[number];
export class PreviewFixture implements FixtureTransport {
  readonly kind = 'fixture' as const;
  scenario: Scenario = 'confirmed';
  private listeners = new Set<(message: unknown) => void>();
  private disconnectListeners = new Set<(event: FixtureDisconnect) => void>();
  private timers = new Set<ReturnType<typeof setTimeout>>();
  readonly requests: Request[] = [];
  constructor(private delayMs = 650) {}
  subscribe = (listener: (message: unknown) => void) => {
    this.listeners.add(listener);
    return () => {
      this.listeners.delete(listener);
    };
  };
  onDisconnect = (listener: (event: FixtureDisconnect) => void) => {
    this.disconnectListeners.add(listener);
    return () => {
      this.disconnectListeners.delete(listener);
    };
  };
  send(request: Request) {
    this.requests.push(request);
    const scenario = this.scenario;
    if (scenario === 'timeout') return;
    const timer = setTimeout(() => {
      this.timers.delete(timer);
      if (scenario === 'disconnect') {
        for (const listener of this.disconnectListeners)
          listener({ id: request.id, device: request.device });
        return;
      }
      const result =
        request.action === 'readTouch'
          ? initialConfig()
          : request.action === 'previewSaveGestures'
            ? cloneDocument(request.args)
            : cloneConfig(request.args);
      const message =
        scenario === 'error'
          ? { id: request.id, error: 'Fixture rejected the save.' }
          : { id: request.id, result: { ...result, queued: scenario === 'queued' } };
      for (const listener of this.listeners) listener(message);
    }, this.delayMs);
    this.timers.add(timer);
  }
  dispose() {
    for (const timer of this.timers) clearTimeout(timer);
    this.timers.clear();
    this.listeners.clear();
    this.disconnectListeners.clear();
  }
}
