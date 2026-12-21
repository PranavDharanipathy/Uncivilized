---
name: horizonx
description: Find and add HorizonX animated UI components, device mockups, image textures, WebGL shaders, custom cursors, placeholder logos, landing page templates, UI kits, design systems, 3D models, game assets, 3D environments and icon libraries through the HorizonX MCP server. Use when the user asks for a visual effect, animated section, shader or texture background, custom cursor, placeholder logo, device mockup, ready-made landing page, UI kit, design system, 3D model, icon set, or mentions HorizonX.
---

# HorizonX

The `horizonx` MCP server exposes two catalogues plus catalogue discovery and quota checks:

- **Components** (generated code: HTML, Svelte or React): animated UI components, device/product mockups, image textures, WebGL shaders, custom cursors and Logoipsum placeholder logos.
- **Library** (ready-made files): landing pages, templates, UI kits, design systems, images, videos, 3D models (glTF), open-source icon libraries (SVG), plus sounds, game assets and 3D environments where enabled on the server.

Pick Components for an element dropped into an existing page, Library for a whole page, kit or asset pack, and `browse_catalogue` for open-ended discovery ("what do you have", "what is new", "what is popular").

## Auth & Membership

- If `horizonx` tools are missing or fail with auth errors, tell the user to sign in (`/mcp` in Claude Code, `codex mcp login horizonx` in Codex; full setup at https://horizonx.so/mcp).
- An active HorizonX membership is required. If the server reports membership is required, tell the user plainly and stop. Do not mention plans or prices unless asked.
- Call `get_quota` before planning bulk exports or asking to download Premium files; it spends nothing.

## Components Workflow

1. **Discover / Search.** Call `search_components` with a plain-language description ("text that follows a curve", "grainy gradient background", "geometric placeholder logo"). Filter with `kind` (`component`, `texture`, `mockup`, `shader`, `cursor`, `logo`), `category`, or `sort` (`relevance`, `newest`, `popular`, `trending`).
2. **Choose.** Compare candidates using the returned summary, cover image and preview video. If the user only asked to browse or compare, present the top matches with their `editorUrl` and stop without exporting.
3. **Inspect.** Call `get_component` once on the chosen slug to read valid parameters, current defaults, ranges, `similar` and `alsoUsed`.
4. **Export.** Call `export_component` with:
   - `framework`: `react` for React/Next.js, `svelte` for Svelte/SvelteKit, `html` for Vue, Astro or plain HTML.
   - `parameters`: only keys returned by `get_component` when overriding defaults (unknown keys are dropped silently).
5. **Place it.** Block 1 is filename and usage hint; block 2 is the code. Write it next to similar components (`components/`, `src/lib/components/`, etc.) and import it. Keep exported code intact; only mockups load runtime assets/models from HorizonX.

### Kind-specific rules

- **Textures:** pass the user's image via `images` (same-origin or CORS-enabled URL); otherwise the sample image is used.
- **Mockups:** pass user screenshots/videos via `images` (or `logo` for Glass Tile), same CORS rules. Exports are interactive embeds; still PNG/JPG/MP4 renders happen in the browser at `editorUrl`.
- **Cursors:** mount once per site in the root layout (`<script>` before `</body>` or `<style>` in `<head>` for HTML; root layout for Svelte/React). Ask before replacing an existing custom cursor.
- **Logos:** `kind: logo` (`logo-<slug>`), exports as inline SVG (`html`) or a Svelte/React wrapper. Supports `theme` (`light`/`dark`) and `variant` (`full`/`mark` where available). Counts as one export like any component.

### Export limits & refund rule

Each new component or logo spends one export from the member's daily and 30-day rolling allowances (re-exporting the same slug within 30 days is free, so iterate parameters freely). Any export or download ends first-payment refund eligibility. On a limit error, relay the server's message and reset time without retrying.

## Library Workflow

1. **Search.** Call `search_library` with plain language. Optional filters: `category` (use names from `browse_catalogue` or the server's tool description, including `Code`, `UI/UX`, `Landing Pages`, `Assets`, `Design Systems`, `Game Assets`, `3D Environments`, or Assets sections like `3D`, `Icons`, `Imagery`, `Videos`, `Sounds`), `stack` (`Three.js`, `React`, `Next.js`, `Tailwind CSS`, `GSAP`, `Figma`, etc.), `theme` (`light` or `dark`), and `sort`.
2. **Inspect.** Call `get_library_item` to verify format (code vs Figma vs media), file list and sizes, live demo link, `similar` and `alsoUsed`. Pass `contents: true` to inspect the zip file tree, README, dependencies and config schemas before spending a download (free, Premium included).
3. **Download.** Call `download_library_item` only when the user wants the files. Links expire in ~5 minutes, so fetch immediately (e.g. `curl -L -o <file> "<url>"`). Re-downloading the same product within the day (standard) or calendar month (Premium) is free.
4. **Premium approval.** If `download_library_item` returns `confirmationRequired`, show the member's remaining Premium allowance, note that any download ends first-payment refund eligibility, ask for explicit approval, and only then re-call with `confirm_premium: true`.

### Open-source assets

Third-party icon packs, 3D models and sounds ship with their original open-source licence (named in `get_library_item`). Keep the licence file in the project and mention it.

### Design systems (`DESIGN.md`)

For a product in the `Design Systems` category, call `get_design_md` to fetch its YAML-front-matter tokens and UI rules. Save as `DESIGN.md` at the project root and map its tokens to the project's theme (CSS variables / Tailwind config) rather than hard-coding values.

- Reading `DESIGN.md` never spends an extra download, but **Premium design systems require downloading first** via `download_library_item` (following the Premium approval step above).
- If a kit has no design tokens (e.g. Figma-only), offer `get_library_item` / `download_library_item` instead.

## Good Habits

- Ask one short question only when genuinely ambiguous. If asked to build, search, choose and implement; if asked for options, present matches with `editorUrl`/`pageUrl` first.
- Use `similar` and `alsoUsed` to suggest complementary components or Library items when helpful.
- Mention which HorizonX item was used and its `editorUrl` or `pageUrl` so the user can customize it later.
