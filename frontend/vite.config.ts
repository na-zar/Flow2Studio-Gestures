import { copyFileSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { defineConfig } from 'vite';

export default defineConfig({
  base: './',
  define: { 'process.env.NODE_ENV': JSON.stringify('production') },
  build: {
    outDir: '../dist/frontend',
    emptyOutDir: true,
    target: 'safari15',
    cssTarget: 'safari15',
    sourcemap: false,
    lib: {
      entry: fileURLToPath(new URL('./src/main.tsx', import.meta.url)),
      name: 'FlowGesturePreview',
      formats: ['iife'],
      fileName: () => 'preview.js',
      cssFileName: 'preview',
    },
  },
  plugins: [
    {
      name: 'local-preview-html',
      generateBundle() {
        this.emitFile({
          type: 'asset',
          fileName: 'index.html',
          source: readFileSync(new URL('./index.html', import.meta.url), 'utf8'),
        });
      },
      closeBundle() {
        copyFileSync(
          new URL('./THIRD-PARTY-NOTICES.txt', import.meta.url),
          new URL('../dist/frontend/THIRD-PARTY-NOTICES.txt', import.meta.url),
        );
      },
    },
  ],
});
