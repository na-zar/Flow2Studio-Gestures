// Run deliberately after dependency/source updates; output is reviewed and committed.
import { readFile, writeFile } from 'node:fs/promises';

const root = new URL('../', import.meta.url);
const packageJson = JSON.parse(await readFile(new URL('package.json', root), 'utf8'));
const packages = new Map();
async function visit(name) {
  if (packages.has(name)) return;
  const directory = new URL(`node_modules/${name}/`, root);
  const pkg = JSON.parse(await readFile(new URL('package.json', directory), 'utf8'));
  const license = await readFile(new URL('LICENSE', directory), 'utf8');
  packages.set(name, { version: pkg.version, license });
  for (const dependency of Object.keys(pkg.dependencies ?? {})) await visit(dependency);
}
for (const name of Object.keys(packageJson.dependencies)) await visit(name);
const pin = '28ec0d7ad085fac9a03605318684cc8faa29917b';
const sourceLicense = await readFile(new URL('vendor/shadcn-ui.LICENSE.txt', root), 'utf8');
let output = `Flow2Studio frontend runtime notices\n\nSource-owned Switch: shadcn/ui, Radix/new-york-v4 family.\nSource: https://github.com/shadcn-ui/ui/blob/${pin}/apps/v4/registry/new-york-v4/ui/switch.tsx\nLicense: https://github.com/shadcn-ui/ui/blob/${pin}/LICENSE.md\nPinned/retrieved 2026-12-05. Manual source adaptation; no generator/CLI used.\nChanges: individual @radix-ui/react-switch import; conventional scoped CSS replaces\nTailwind/cn; removed unused size variant and client directive; retained Root/Thumb,\nprops and data-slot pattern. The local source is maintained by this project.\n\n${sourceLicense}\n\nRuntime dependency notices (full installed license texts):\n`;
for (const [name, { version, license }] of [...packages].sort(([a], [b]) => a.localeCompare(b))) {
  output += `\n--- ${name}@${version} ---\n${license}\n`;
}
await writeFile(new URL('THIRD-PARTY-NOTICES.txt', root), `${output.trimEnd()}\n`);
console.log(`Wrote shadcn source notice and ${packages.size} runtime dependency licenses.`);
