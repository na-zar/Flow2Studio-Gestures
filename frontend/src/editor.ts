import { PreviewAdapter, type FixtureTransport } from './adapter.js';
import { canSave, cloneDocument, DEVICES, dirty, editable, initialDocument, sameScope, scopeOf, validDocument, type Device, type EditorState, type PreviewDocument } from './model.js';

export class Editor {
  private state: EditorState = { device: DEVICES[0], connected: true, epoch: 1, revision: 0, draft: initialDocument(), confirmed: initialDocument(), phase: 'idle', error: null };
  private listeners = new Set<() => void>();
  private drafts = new Map<string, EditorState>();
  private adapter: PreviewAdapter;
  private unsubscribeDisconnect: () => void;
  constructor(transport: FixtureTransport, timeoutMs?: number) {
    this.adapter = new PreviewAdapter(transport, timeoutMs);
    this.syncScope();
    this.unsubscribeDisconnect = transport.onDisconnect(() => this.disconnect());
  }
  getSnapshot = () => this.state;
  subscribe = (listener: () => void) => { this.listeners.add(listener); return () => { this.listeners.delete(listener); }; };
  private emit() { this.syncScope(); for (const listener of this.listeners) listener(); }
  private syncScope() { this.adapter.setScope(this.state.connected ? scopeOf(this.state) : null, this.state.device?.capability); }
  select(device: Device | null) {
    if (device?.id === this.state.device?.id) return;
    if (this.state.device) this.drafts.set(this.state.device.id, this.state);
    const old = device ? this.drafts.get(device.id) : undefined;
    this.state = {
      device, connected: !!device, epoch: this.state.epoch + 1, revision: old?.revision ?? 0,
      draft: old ? cloneDocument(old.draft) : initialDocument(), confirmed: old ? cloneDocument(old.confirmed) : initialDocument(),
      phase: old && dirty(old) ? 'draft' : 'idle', error: null,
    };
    this.emit();
  }
  edit(update: (draft: PreviewDocument) => void) {
    if (!editable(this.state)) return;
    const draft = cloneDocument(this.state.draft);
    update(draft);
    if (!validDocument(draft)) return;
    this.state = { ...this.state, draft, revision: this.state.revision + 1, error: null, phase: this.state.connected ? 'draft' : 'disconnected' };
    if (!dirty(this.state) && this.state.connected) this.state = { ...this.state, phase: 'idle' };
    this.emit();
  }
  disconnect() {
    this.state = { ...this.state, connected: false, epoch: this.state.epoch + 1, phase: 'disconnected', error: null };
    this.emit();
  }
  reconnect() {
    if (!this.state.device) return;
    this.state = { ...this.state, connected: true, epoch: this.state.epoch + 1, phase: dirty(this.state) ? 'draft' : 'idle', error: null };
    this.emit(); // Fixture only: no discovery, capability handshake, or replay.
  }
  async save() {
    if (!canSave(this.state)) return;
    const scope = scopeOf(this.state);
    this.state = { ...this.state, phase: 'applying', error: null };
    this.emit();
    try {
      const result = await this.adapter.request('previewSaveGestures', this.state.draft);
      if (!sameScope(scope, scopeOf(this.state)) || !this.state.connected) return;
      this.state = result.outcome === 'queued'
        ? { ...this.state, phase: 'queued' }
        : { ...this.state, phase: 'confirmed', confirmed: cloneDocument(result.config), draft: cloneDocument(result.config) };
    } catch (error) {
      if (!sameScope(scope, scopeOf(this.state)) || !this.state.connected) return;
      this.state = { ...this.state, phase: 'error', error: error instanceof Error ? error.message : 'Preview save failed.' };
    }
    this.emit();
  }
  dispose() { this.adapter.dispose(); this.unsubscribeDisconnect(); this.listeners.clear(); }
}
