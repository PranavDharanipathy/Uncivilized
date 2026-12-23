# Windows and controls

How the launcher, the game window and the menus must behave. The owner asked for this after the first versions felt "cursed": a fixed window, sliders that did
not slide and scrolling that jumped. The test for every control: **would someone who has never seen this app, but uses others every day, be surprised?**

## Windows
- Resizable from all edges and corners, with a sensible smallest size. The layout adapts; nothing is cut off or overlaps.
- Minimise, maximise / restore, close, in that order. Double-click on the title bar, snapping and Windows 11 snap layouts work.
- Opens where it was left, unless that screen is gone. Looks sharp at any display scaling.
- **Never ask about window or fullscreen before starting.** The game opens in a window; F11 or Alt+Enter switches at any time and is remembered.
- The picture keeps drawing while the window is being resized.

## Controls
| Control | Must do |
| --- | --- |
| Anything clickable | Show hover and pressed states. Act when the button is **released over the same control**; sliding off cancels |
| Slider | The knob follows the pointer from press to release, even when the pointer wanders off. Clicking the track jumps there. Arrow keys step |
| Switch | Click, drag, or Space. A drag decides by where it ends; a small nudge springs back. It moves smoothly |
| One of a few | Show every choice side by side; click the one you want. Never a button that cycles blindly |
| Scrolling | Glides, follows the wheel setting in Windows, has a draggable bar, and moves the focused row into sight. **The wheel never changes a value** |
| Keyboard highlight | Tab (and Shift+Tab) moves it, in the launcher and the game menus. **Pressing anywhere else lets go of it**: no row or control stays highlighted after a click on empty space. The next Tab or arrow starts again from an end |
| All of them | Work with mouse, keyboard and controller, show which one has focus, take effect at once and are saved. No Apply button |

## Building them
- **Launcher:** use the standard WPF controls and restyle them in `launcher/Theme.xaml`. Do not draw a control by hand: the standard ones already know keyboard, touch and
  screen readers. `Controls.cs` holds the only two exceptions, both built on standard classes.
- **Game menus:** drawn by the game, so `ui.cpp` implements the rules above once, in `uiPointer` and `uiWheel`. New screens use those; none handles the mouse itself.

## HorizonX
The owner asked (2026-12-20) that every screen where the player picks, configures or sets something is designed with the **HorizonX** skill: the game's menus, settings,
mission briefs and HUD, and the launcher. The skill is in `.claude/skills/horizonx/SKILL.md` and its server is configured in `.mcp.json` (`horizonx`, Streamable HTTP).
It needs the owner to sign in once (`/mcp`) and an active HorizonX membership; if it is not connected, say so and stop rather than designing without it.

HorizonX exports web code (HTML, Svelte, React). **This project has no browser or webview**, so nothing it exports is pasted in. Use it like this:
- **Design systems:** `get_design_md` → save as `DESIGN.md` at the root, then map its tokens to `launcher/Theme.xaml` and the colour, size and font constants at the top of `ui.cpp`.
  Plus Jakarta Sans stays the interface font unless the owner says otherwise.
- **Icons:** open-source SVG packs from the Library; turn each path into a Direct2D geometry (game) or a WPF `Path` (launcher). Keep the licence file and mention it.
- **Components, mockups, shaders:** as reference only. Rebuild the look natively in `ui.cpp` / XAML / HLSL, keeping the control rules above.
- Mention the HorizonX item and its `editorUrl` or `pageUrl` in the report.

## Answering at once (the optimistic interface)
An optimistic interface shows the result of what you did **before the program has confirmed it**, and puts it right afterwards if it turns out to be wrong. It
exists because a person feels a delay of a tenth of a second between hand and screen, and reads a control that waits as broken or heavy.

**Use it when all of these hold:**
- the action nearly always succeeds (moving a slider, flipping a switch, picking one of a few, moving the highlight, scrolling);
- the program can know the result itself without waiting for anything slow (a disk, another process, the graphics card);
- being wrong for a moment costs nothing and can be put back without the person having acted on it.

**How:** change what is shown on the same frame as the input; do the slow part (writing the settings file, rebuilding a render target) afterwards and off the path of
the hand; if it fails, put the control back to the truth and **say so in words**. Never fail silently: an interface that shows a setting it did not save is lying.

**Do not use it when:**
- **the result is the world's to decide.** Nothing in the simulation is ever shown ahead of the physics: a hand is not drawn gripping before it has grip, a jump does
  not start before the legs have pushed, a branch does not hold before it has taken the load. In this game that is the core principle, not a style choice. The
  body's answer must be immediate because the simulation is fast (240 steps a second, input read every step), never because it is predicted;
- it cannot be undone, or would be acted on at once: deleting a save, resetting progress, quitting. These wait for the real result, and ask first;
- the outcome is uncertain or slow in a way the person should know about: starting the game, loading the world, building after an update. Show honest progress
  (what is happening, and how far along when that is known) instead of a result that has not happened;
- a failure would arrive after the person has moved on and could no longer connect it with what they did.

**Where this stands today:** sliders, switches and choices in the launcher and the game take effect at once and are saved (no Apply button), which is the optimistic
pattern. The launcher's `Set` writes the settings file and **ignores a failed write**, which breaks the "say so" rule: see "Known debt" in `docs/architecture.md`.
The Play button waits for the game process to exist before it says the game is running, which is right.

## Checking them
- A press on empty space cannot be posted to the launcher from outside: Windows presentation code ignores a posted mouse message unless the real pointer is over the
  window. So the launcher answers one test-only message (`Uncivilized.Test.Press`, only when `MONKEY_DATA` is set) by raising the same event a real press raises.
- `launcher/test.ps1` checks both real windows through UI Automation and is a stage of `npm run verify`. `-Shots <folder>` takes pictures: look at the smallest, normal and
  maximised size.
- `settings-pointer` in `tools/play.test.ts` drags, clicks and scrolls the in-game settings.
- `launcher/test.ps1 -Mouse` uses the **real pointer**. Run it only when nobody is using the PC. It once dragged across the owner's other windows; it now stops if another
  window is in the way, but it still takes over the pointer.
