import {
  type Capability,
  cloneConfig,
  cloneDocument,
  type PreviewDocument,
  type Scope,
  sameScope,
  type TouchConfig,
  validConfig,
  validDocument,
} from './model.js';

type Contracts = {
  readTouch: { args: Record<string, never>; result: TouchConfig };
  setTouch: { args: TouchConfig; result: TouchConfig };
  // Fixture-only namespace. Never forward this action to the native bridge.
  previewSaveGestures: { args: PreviewDocument; result: PreviewDocument };
};
type Action = keyof Contracts;
export type Request = {
  [A in Action]: { id: number; action: A; args: Contracts[A]['args']; device: string };
}[Action];
export type Reply<T = TouchConfig | PreviewDocument> = {
  config: T;
  outcome: 'queued' | 'confirmed';
};
export type FixtureDisconnect = { id: number; device: string };
export interface FixtureTransport {
  readonly kind: 'fixture';
  send(request: Request): void;
  subscribe(listener: (message: unknown) => void): () => void;
  onDisconnect(listener: (event: FixtureDisconnect) => void): () => void;
}
type Pending = {
  scope: Scope;
  action: Action;
  timer: ReturnType<typeof setTimeout>;
  resolve: (reply: Reply) => void;
  reject: (error: Error) => void;
};
export class ObsoleteRequest extends Error {}
export class PreviewAdapter {
  private sequence = 0;
  private scope: Scope | null = null;
  private capability: Capability = { touch: false, freshness: 'unknown' };
  private pending = new Map<number, Pending>();
  private unsubscribe: () => void;
  private unsubscribeDisconnect: () => void;
  private disposed = false;
  constructor(
    private transport: FixtureTransport,
    private timeoutMs = 1800,
    onDisconnect: () => void = () => {},
  ) {
    if (transport.kind !== 'fixture')
      throw new Error('This entry accepts only an explicit fixture transport.');
    this.unsubscribe = transport.subscribe((message) => this.receive(message));
    this.unsubscribeDisconnect = transport.onDisconnect((event) => {
      const pending = this.pending.get(event.id);
      if (
        !pending ||
        event.device !== pending.scope.device ||
        !sameScope(pending.scope, this.scope)
      )
        return;
      this.cancel();
      this.scope = null;
      onDisconnect();
    });
  }
  setScope(scope: Scope | null, capability: Capability = { touch: false, freshness: 'unknown' }) {
    if (!sameScope(scope, this.scope) || !capability.touch || capability.freshness !== 'fresh')
      this.cancel();
    this.scope = scope;
    this.capability = capability;
  }
  request<A extends Action>(
    action: A,
    args: Contracts[A]['args'],
  ): Promise<Reply<Contracts[A]['result']>>;
  request(action: Action, args: Request['args']): Promise<Reply> {
    if (!['setTouch', 'readTouch', 'previewSaveGestures'].includes(action))
      return Promise.reject(new Error('Unknown Preview action.'));
    if (this.disposed || !this.scope)
      return Promise.reject(new Error('No active fixture session.'));
    if (!this.capability.touch || this.capability.freshness !== 'fresh')
      return Promise.reject(new Error('Fresh supported capabilities are required.'));
    if (this.pending.size)
      return Promise.reject(new Error('A fixture operation is already in flight.'));
    if (action === 'setTouch' && !validConfig(args))
      return Promise.reject(new Error('Invalid touch configuration.'));
    if (action === 'previewSaveGestures' && !validDocument(args))
      return Promise.reject(new Error('Invalid independent Preview document.'));
    const id = ++this.sequence;
    const scope = { ...this.scope };
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        this.pending.delete(id);
        reject(new Error('Preview response timed out.'));
      }, this.timeoutMs);
      this.pending.set(id, { scope, action, timer, resolve, reject });
      try {
        const request =
          action === 'previewSaveGestures'
            ? ({
                id,
                action,
                args: cloneDocument(args as PreviewDocument),
                device: scope.device,
              } as const)
            : action === 'setTouch'
              ? ({
                  id,
                  action,
                  args: cloneConfig(args as TouchConfig),
                  device: scope.device,
                } as const)
              : ({ id, action, args: {}, device: scope.device } as const);
        this.transport.send(request);
      } catch (error) {
        this.finish(id);
        reject(error instanceof Error ? error : new Error('Fixture transport failed.'));
      }
    });
  }
  private finish(id: number) {
    const p = this.pending.get(id);
    if (p) clearTimeout(p.timer);
    this.pending.delete(id);
    return p;
  }
  private receive(message: unknown) {
    if (!message || typeof message !== 'object') return;
    const m = message as { id?: unknown; result?: unknown; error?: unknown };
    if (typeof m.id !== 'number' || !Number.isInteger(m.id) || m.id === 0) return;
    const p = this.finish(m.id);
    if (!p) return;
    try {
      if (!sameScope(p.scope, this.scope)) {
        p.reject(new ObsoleteRequest('Obsolete fixture response.'));
        return;
      }
      if (m.error != null && typeof m.error !== 'string') {
        p.reject(new Error('Invalid fixture error.'));
        return;
      }
      if (typeof m.error === 'string' && m.error) {
        p.reject(new Error(m.error));
        return;
      }
      if (p.action === 'previewSaveGestures' ? !validDocument(m.result) : !validConfig(m.result)) {
        p.reject(new Error('Invalid fixture response.'));
        return;
      }
      const queued = (m.result as { queued?: unknown }).queued;
      if (queued !== undefined && typeof queued !== 'boolean') {
        p.reject(new Error('Invalid fixture queue state.'));
        return;
      }
      p.resolve({
        config:
          p.action === 'previewSaveGestures'
            ? cloneDocument(m.result as PreviewDocument)
            : cloneConfig(m.result as TouchConfig),
        outcome: queued ? 'queued' : 'confirmed',
      });
    } catch (error) {
      // Normalization can fail even after a structurally valid first read.
      // The timer is already cleared, so this path must settle the request.
      p.reject(error instanceof Error ? error : new Error('Invalid fixture response.'));
    }
  }
  cancel() {
    for (const p of this.pending.values()) {
      clearTimeout(p.timer);
      p.reject(new ObsoleteRequest('Fixture session or draft changed.'));
    }
    this.pending.clear();
  }
  dispose() {
    this.disposed = true;
    this.cancel();
    this.unsubscribe();
    this.unsubscribeDisconnect();
    this.scope = null;
  }
}
