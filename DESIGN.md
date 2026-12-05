# Design direction

Use Linear's purposeful, clear interaction principles as input. Build for this
keyboard and its actual constraints. Visual similarity alone is insufficient.
Research and architecture decisions live in docs/research and docs/adr.

- Give each view one clear task and a restrained hierarchy. Use familiar names:
  Keyboard, Keys, Touch gestures, Macros, Settings.
- Keep device identity, connection, and support status visible. Explain why an
  action is unavailable beside the action.
- Represent local edits, saving, verified on keyboard, queued, and failed states
  distinctly. A local preference or cache is never device confirmation.
- Keep common controls simple. Reveal per-zone, Fn, and timing details when
  requested. Preserve context through selection, errors, and reconnects.
- Tap, long press, ordinary up/down and armed alternate up/down assignments are
  independent for every profile, zone and physical Fn context. Disclosure may
  simplify the view; it must never couple assignments or discard hidden values.
  Preview support and native onboard capability must have distinct state.
- Support keyboard navigation, visible focus, labelled controls, sensible focus
  restoration, reduced motion, text contrast, and narrow window layouts.
- Prefer reusable shadcn/ui primitives for new frontend work if the researched
  build and WebKit compatibility gate passes. Bundle all runtime assets locally.
  Preserve the existing native hardware bridge during staged UI migration.
- Use one spacing, typography, color, focus, and motion system. Avoid decorative
  gradients, excessive panels, fabricated activity, or misleading success.
- Review complete interaction states, not only the happy-path screenshot. Use
  Impeccable's inspected, pinned design guidance after installation and record
  what was actually reviewed. Optional hooks or services need their own scope.

These are current project constraints. Concrete component tokens and page
composition follow the UI architecture decision and the first reviewed slice.
