# Gravitone Prism: UX and Screen Design

**Status:** working document — describe the current interface, then change it as the instrument grows.
**Audience:** the owner, a designer, or an AI agent preparing firmware screen mockups.
**Purpose:** provide a readable starting point for mockups and discussion, not freeze the product design.

## How to use this document

Treat the sections marked **Current** as a description of the interface to mock up today. Treat **Open for change** as invitations to explore. The owner has the final say on the instrument's behavior and appearance. An agent should propose screen images and explain any assumptions; it should not treat an idea in this document as approval to implement it.

When extending the document, add a short dated note to [Design notes](#design-notes) rather than silently replacing an old decision. Keep sketches, screenshots, and image prompts alongside the relevant section or under `docs/`. Update this guide when the shipped interface changes enough to make it misleading.

## The instrument in a few words

Gravitone Prism is a compact, hands-on synthesizer. Its interface is designed around the FM-1's small 240 × 240 display, four parameter knobs, section buttons, and a small set of encoders. A player should be able to move quickly between sound-shaping pages, see what the four knobs currently control, and return to a patch without navigating a deep menu tree.

The interface should feel like an instrument first: concise labels, clear control-to-screen relationships, immediate feedback, and enough visual character to be recognizable without making the screen hard to read.

## Current hardware and visual language

### Screen and palette

- Display: 240 × 240 pixels.
- Background: muted pale sage (`#C9CCB8`); primary ink: near-black (`#1A1A1A`).
- Each of the four parameter columns has a stable accent color: orange, blue, green, and muted red. The same palette distinguishes patch banks A–D.
- Selected rows use a dark fill and pale text. Disabled or inactive details use a softer version of the relevant color.
- The screen uses a pixel-inspired style. Tiny5 is the main small text face; Bitcount is used for prominent control labels. The boot splash is a visual reference for the product identity.
- Favor strong alignment and generous separation. Long names should be shortened or clipped deliberately, never collide with neighboring columns.

The exact coordinates and color values are maintained in [`assets/layout.json`](assets/layout.json). That file is a useful reference for mockups, but it is not a requirement that every future screen reuse the parameter-page geometry.

### Repeating status information

Most screens share a compact header with CPU/audio status, battery indication, screen title, and patch or bank context where relevant. Parameter screens also show a global page position at the top center and a local page position near the patch name. Preserve these landmarks when designing related screens unless a mockup explains why another arrangement is clearer.

## Current navigation model

The interface favors direct access and remembers useful places:

- **Four knobs (K1–K4):** adjust the four controls shown on the current page. Each control has a matching colored column and a visible value or choice.
- **SELECT encoder:** moves through the synth parameter pages in one continuous sequence, wrapping at its ends. Macro assignment pages form their own sequence while that menu is open. Chord, settings, and other special screens are outside the ordinary synth-page sequence.
- **Section buttons:** act as bookmarks. The first press goes to that section's first page; repeated presses step through its pages and wrap within the section.
- **PRESETS encoder:** opens/browses the preset list. The octave buttons switch patch banks A–D.
- **ALGORITHM encoder:** changes the model or type for the current control when that page supports it.
- **HOME:** a short press in the macro assignment menu advances the macro bookmark. Holding HOME opens or leaves the macro assignment menu; holding it while there returns to the first global parameter page. A parameter section button leaves the macro menu for that section.
- **Settings:** use a traditional list-and-submenu presentation. Bluetooth MIDI connection is a submenu under MIDI.

Exact button handling can evolve. A mockup should show the expected action beside the relevant screen, especially for less obvious long presses, overwrite confirmation, and submenu entry.

## Current screen families

These are the main patterns to use as a starting point. They are descriptions, not a complete feature inventory.

### 1. Sound parameter pages

The primary working screen presents four tall colored columns. Each column identifies its knob, shows the parameter name and current value, and uses a segmented indicator for continuous values or a text choice for enumerated values. Page and patch context sit above the columns.

**Design goals:**

- Make the K1–K4 mapping obvious at a glance.
- Show exact values as well as a visual indication where practical.
- Keep parameter names legible when rotated or stacked in a narrow column.
- Make enum/model changes visibly different from continuous adjustment.
- Keep a stable global page count so turning SELECT has a predictable destination.

Current parameter groupings and page contents can change as the instrument evolves. The included reference images are examples, not a definitive page inventory. Do not invent a permanent page order from an old screenshot. If designing for a particular firmware version, request its current parameter list and page map as additional project materials.

### 2. Macro assignment pages

The macro menu is a separate mode entered by holding HOME. Four macro controls occupy the first global page. Assignment pages let the player choose destinations and amounts using the four knobs. Destination labels identify both the parameter's page and its parameter name, with the macro slot shown beneath it. HOME can bookmark macro assignment pages; holding HOME returns to the first global page.

**Open for change:** make the distinction between *performing* with macros and *editing their assignments* unmistakable, while keeping entry and exit quick.

### 3. Preset browser

The preset screen is a bank-colored list. Five rows are visible, with the selected patch centered and highlighted. A vertical segmented scrollbar gives a sense of position in the bank. Bank name and a concise octave-button hint sit around the list.

The browser should make it clear which bank is active and which patch will load if the player confirms or leaves the browser. Empty slots remain navigable and are visibly unnamed rather than appearing to contain a patch.

### 4. Save patch screen

The save screen keeps the selected bank and target slot visible while editing a patch name. It shows nearby slots, slot occupancy, and concise control hints. Replacing an occupied slot uses a separate confirmation overlay that names both the existing and incoming patch.

This is a good pattern for consequential actions: keep context visible, state the consequence plainly, and provide a clear cancel route.

### 5. Settings and device information

Settings use a traditional vertical list rather than the four-column sound-editing layout. Related items are grouped into pages or submenus (for example, MIDI and its Bluetooth MIDI connection page). DEVICE/performance information includes useful live diagnostics such as CPU, xruns, core state, and effective voices. About information should stay brief and product-focused.

Use list rows for choices and navigation, and show the current value in a consistent, easy-to-scan position. A submenu should have a clear title and a reliable way back.

### 6. Chord and performance-specific screens

Chord mode and other special performance screens can have a different layout from sound editing. They should prioritize playable controls and explain alternate modes such as strum behavior without crowding the screen. They do not need to be inserted into the normal global parameter-page sequence.

### 7. Boot splash and identity

The splash uses the Gravitone logo and establishes the instrument's visual tone. Treat it as branding inspiration, not a template for dense control screens. Keep boot artwork and interface labels readable at the actual display size.

## Interaction principles

Use these as review questions, not rigid laws:

1. **Show the control relationship.** A player should be able to tell which physical control changes which on-screen item.
2. **Make navigation predictable.** Similar actions should have similar results across screens; long-press behavior must be signaled where it is not discoverable.
3. **Keep the sound-editing path shallow.** Moving between oscillator, filter, modulation, and effect pages should not require backing through nested menus.
4. **Preserve context.** Keep patch identity, bank, or current settings section visible when it helps orient the player.
5. **Make state changes visible.** Show selected, active, bypassed, empty, changed, and unavailable states clearly.
6. **Protect against costly mistakes.** Confirm destructive overwrites and explain the choice in plain language.
7. **Support quick scanning.** Prefer short names, aligned values, consistent units, and a restrained number of visual treatments.
8. **Design for the actual device.** A mockup must fit 240 × 240 pixels and account for the physical controls, not just look good on a large screen.
9. **Keep spoken feedback useful.** Screens should have a concise screen-reader description and important selections should be announced.
10. **Treat sound and CPU as part of usability.** When a choice affects voice capacity, performance, or sound character, make that consequence understandable where the player chooses it.

## Preparing mockups with another agent

For each proposed screen or flow, provide:

- **Purpose:** what the player is trying to do.
- **Entry and exit:** the control action that opens it and how to leave.
- **Visible state:** the title, selected item, values, page/bank context, and status indicators.
- **Control map:** what each knob, encoder, and button does on this screen.
- **States:** normal, selected, empty/unavailable, changed, and any confirmation or error state.
- **Transitions:** one or more annotated frames showing how the interface responds to an action.
- **Assumptions and questions:** what is not decided and needs the owner's review.

Mockup workflow:

1. Read this guide and [`assets/layout.json`](assets/layout.json). If the target synth has an existing firmware or product spec, read the relevant parts as additional context.
2. State whether the mockup represents the current device or a proposed redesign.
3. Make the screen at 240 × 240. Include a pixel-accurate view and a short interaction description.
4. When a behavior is uncertain, show the assumption in a note instead of silently turning it into a requirement.
5. Present alternatives when a choice materially changes navigation or control feel.
6. Let the owner annotate, reject, or revise the mockup. Record accepted changes here and in `DECISIONS.md` if they affect product behavior.

An agent should not infer that a mockup has been approved for implementation. Mockups are review artifacts until the owner asks for the next step.

## Open for change

These areas are deliberately not settled by this guide:

- The overall information architecture as new parts such as a sequencer are added.
- Whether a future sequencer is a dedicated mode, section-button destination, or integrated page group.
- How many pages a section should contain and how page counts should adapt when features are disabled.
- Whether long-press gestures remain discoverable as features accumulate.
- The balance between shortcut/bookmark navigation and a more explicit menu system.
- How much CPU, voice-count, and effect-load information belongs in everyday play screens.
- Accessibility improvements, including contrast, animation, and screen-reader phrasing.
- Which labels, icons, and metaphors feel natural to the owner and other players.
- Whether the visual palette and typography should change for future hardware or a larger screen.

When adding a function, describe its player goal first, then decide where it belongs. Existing layout is a useful starting point, not a reason to force every new feature into an unsuitable page.

## Design notes

Add short entries as the UX is reviewed. Suggested format:

> **YYYY-MM-DD — Topic:** What was proposed or changed. Owner response/status. Follow-up needed.

- **2026-12-08 — Initial guide:** Captured the existing compact four-knob page, continuous SELECT navigation, section bookmarks, separate macro menu, list-style settings, preset browser, and save flow. The information architecture remains open for future features.

## Included material

- [`assets/layout.json`](assets/layout.json) — screen dimensions, palette, typography, and detailed current geometry.
- [`assets/reference/`](assets/reference/) — example screen references, including parameter pages, preset browsing, and saving.
- [`assets/settings-mockups/`](assets/settings-mockups/) — owner-provided settings sketches.
- [`assets/fonts/`](assets/fonts/) — the font files used by the current UI and their licence notices.
- [`assets/gravitone-logo.png`](assets/gravitone-logo.png) — boot identity reference.
- [`README.md`](README.md) — contents and portability notes.

Firmware source and evolving product decisions are intentionally not required to understand this portable design guide. When designing a specific firmware revision, use that project's current source and parameter map to verify details.
