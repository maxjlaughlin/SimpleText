# Handoff

## Current State
Planning stage. No code. The user asked for a plan and feature suggestions, and said **not to build yet**.

## Recently Completed
- 2026-12-30: wrote `PLAN.md` (stack, v1 features, build steps, milestones, feature ideas).
- 2026-12-30: user added command palette, find in files and JSON/XML format/validate to v1.

## Next Up / In Progress
- User to review the updated plan; other "Feature ideas" remain unaccepted.
- User to confirm the stack (C++17 + wxWidgets).
- Start milestone 1 only when the user says to build.

## Key Decisions & Gotchas
- Proposed, not yet approved: C++17, wxWidgets 3.4 (Scintilla/Lexilla), CMake, GitHub Actions.
- wxWidgets 3.4.0 was released 2026-12-12; its changelog lists Scintilla 5.0 / Lexilla 5.3 as of 3.3.0.
- JSON formatting must keep key order and number text; use RapidJSON's parse-numbers-as-strings mode. Expat checks XML because pugixml is lenient.
- Size and speed numbers in the plan are unmeasured targets.
- Existing alternatives: Notepad Next (Qt, cross-platform) and Nextpad++ (community Mac port of Notepad++).

## Relevant Files
- `PLAN.md`: design plan
- `README.md`: title only
