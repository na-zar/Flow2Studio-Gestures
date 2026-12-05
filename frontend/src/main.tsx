import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { App } from './App.js';
import { Editor } from './editor.js';
import { PreviewFixture } from './fixture.js';
import './styles.css';

// Deliberately no window.webkit lookup and no native/global response handler.
const fixture = new PreviewFixture();
const editor = new Editor(fixture);
const container = document.getElementById('root');
if (!container) throw new Error('Missing Preview root.');
const root = createRoot(container);
root.render(
  <StrictMode>
    <App editor={editor} fixture={fixture} />
  </StrictMode>,
);
window.addEventListener(
  'pagehide',
  (event) => {
    // A BFCache suspension is resumable; its requests can time out normally.
    if (event.persisted) return;
    root.unmount();
    editor.dispose();
    fixture.dispose();
  },
  { once: false },
);
