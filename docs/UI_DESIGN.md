# eSheep Shepard — Creative Direction

> The frontend north star for eSheep Shepard.
> This document defines the character, visual language, motion, interaction and tone of
> the product. It is not a screen build and contains no final UI code.
>
> Companion documents: `docs/ARCHITECTURE.md`, `docs/SECURITY.md`, `docs/DEVELOPMENT.md`.

---

## 0. Scope

eSheep Shepard is a Windows desktop companion built with Qt 6 Quick and QML. The C++
backend is developed separately. The frontend owns:

- the sheep character and all of its animation;
- the transparent desktop presence;
- contextual communication (bubbles, menu, permission display);
- the Settings notebook and Activity ledger;
- sound, motion and accessibility behaviour.

This document was written before the screens were built and is kept as the creative
direction. The screens now exist: `Sheep.qml`, `Shepard.qml`, `Settings.qml` and
`ActivityHistory.qml` plus the components in `src/ui/components`. The sheep is drawn
procedurally by `SheepArt.qml`, so no image assets are used; the folders under
`assets/` are empty.

Components added in Phase 9, in the same paper-and-ink style:
`ExpandableCard` (a paper slip with a chevron that opens by click or
Space/Enter, instantly while "Calm motion" is on), `LearningMap` (folders and
types as dots on fleece paper, ink lines for patterns, dashed rose lines for
gaps and corrections), `PatternRuleEditor` (type field, folder picker, Save
and Cancel) and `HandoffView` (read-only plain text). Drag and drop is not
built.

---

## 1. Creative North Star

**A small felt sheep lives on your desktop and quietly looks after it.**

The sheep is the product. Not a mascot in a corner of a utility, not a logo with a
"pet" feature attached. It is what the user sees, interacts with and gradually trusts.
When every other window is minimised, the sheep is still there: breathing, blinking,
occasionally wandering to the edge of the screen and looking back.

The feeling we are chasing:

- A computer that feels **inhabited**, not operated.
- **Warmth and craft**, not chrome and glass.
- A companion that is **competent but never clinical**.
- **Quiet competence** — useful things happen without demanding attention.
- **Visible trust** — what the sheep knows and may do is never hidden.

If a screen makes the user feel like an administrator of enterprise software, it is
wrong. If it makes them smile, check on the sheep, and trust it a little more, it is
right.

### 1.1 Design pillars

| Pillar | Meaning | Test |
|---|---|---|
| **The sheep is the interface** | States, permissions and tasks are expressed through the character first, UI second. | Could this be understood by watching the sheep alone? |
| **Warmth over chrome** | Felt, paper, ink and pastoral colour. No corporate blue, glass or neon. | Does it feel made, not assembled? |
| **Quiet competence** | Silence is the default. Attention is earned by something worth saying. | Would a calm person find this interruption welcome? |
| **Visible trust** | Watching, learning, permissions and actions are inspectable and revocable in plain language. | Can the user answer "what does it know about me?" without help? |
| **Crafted, not assembled** | Asymmetry, weighted lines, soft edges, purposeful imperfection. | Does it look like it came from a person, not a component library? |

### 1.2 Product vocabulary

Use these names consistently in UI copy, code comments and design discussion. They are
small, warm and thematically true without becoming a fantasy game.

| Name | Meaning | Where it appears |
|---|---|---|
| **The Fold** | The folders the sheep may watch. | Settings, first run, status copy |
| **The Bell** | The sheep's collar bell; also the current permission level. | Character, Settings, tooltips |
| **The Ledger** | The honest record of what the sheep did and learned. | Activity History |
| **The Notebook** | The settings panel. | Settings |
| **The Meadow** | The desktop itself. Used sparingly, mostly in About. | About, empty states |

These are labels, not a second interface language. If a user would not understand
"Fold", the plain explanation ("folders I watch") sits beside it.

---

## 2. Character Bible

### 2.1 Personality

The sheep is gentle, slightly hapless and endearingly earnest.

- **Curious** — perks up when something new appears (a download, a change).
- **Diligent** — takes its small jobs seriously and carries things carefully.
- **Sleepy** — dozes when the user is idle; wakes with a little startle.
- **Honest** — shows what it is doing and what it has learned, plainly.
- **Never smug, never chirpy.** No upbeat helper energy. It never says "Great!" and it
  never congratulates itself for doing its job.

It is a guardian, but a modest one: a watchful farmdog in wool, not a hero. Its charm
lives in small, unrequested moments, not in constant performance.

### 2.2 Name and address

The sheep has no default name. It introduces itself as "your sheep" and speaks in the
first person only when it is reporting or asking something. The user may name it in the
Notebook; the name is used sparingly, mostly in the About page and the first-run
greeting. Avoid making the UI call the user "friend" or "buddy".

### 2.3 Visual anatomy

**Silhouette first.** The character must read as a sheep at 64 DIP and across a room.

| Feature | Direction |
|---|---|
| **Body** | A soft, pear-shaped cloud of wool with three gentle top lobes. Wider at the base. No hard geometric construction. |
| **Head** | Low and forward, partially merged into the wool. A rounded wedge, not a separate ball. |
| **Ears** | Two long, droopy felt ears. The left ear is slightly more floppy than the right. Ears are the main emotional antennae. |
| **Legs** | Four stubby, dark-hoofed legs. Short enough to look slightly overburdened by wool. |
| **Face** | Two large ink-dot eyes with a single tiny highlight, a small ink nose, and a minimal "w"-shaped mouth. No eyeballs with whites. |
| **Collar** | A narrow leather strap with a brass bell at the throat. The bell's charm carries the permission level. |
| **Signature marks** | A cowlick tuft on the crown and a small stitched slate patch on the right rump. These make this sheep *this* sheep. |
| **Tail** | A small wool puff, visible only in side and rear poses. |

**Proportions** (at the 128 DIP reference height):

- Wool mass: ~55% of total height.
- Head: ~42% of total height, tucked forward.
- Legs: ~12% of total height, visible below the wool.
- Eye spacing: roughly one eye-width apart.
- Bell: ~14% of total height, deliberately a little too large. Imperfection is charm.

**Line and fill:**

- A single confident ink outline defines the silhouette. Weight varies from 3–4 px at
  2x art, heavier underneath and lighter on top.
- Fills are flat felt with one soft shade tone underneath, never a glossy gradient.
- Wool edges are scalloped but restrained: 5–7 lobes, not a fractal.
- No arms, no clothes, no accessories beyond the collar. The sheep stays a sheep.

**Simplification by size:**

| Rendered height | Keep | Drop |
|---|---|---|
| 96–192 DIP | Everything, including patch, blush and eye highlight. | — |
| 80–95 DIP | Patch, cowlick, eye highlight; simplify wool lobes. | Blush, fine stitches |
| 64–79 DIP | Silhouette, eyes, ears, collar, bell. | Patch, cowlick, mouth detail, wool shading |

At no size should the face become a smiley. The default expression is calm attention.

### 2.4 Expression sheet

Eyes and ears carry almost all expression. The mouth stays minimal.

| Expression | Eyes | Ears | Body / mouth | Used for |
|---|---|---|---|---|
| **Neutral** | Soft dots, slow blink | Relaxed, slightly uneven | Level posture, tiny mouth | Default idle |
| **Curious** | Wide, highlight enlarged | Forward, one raised | Head tilt 6–10°, lean forward | New file, new pattern |
| **Happy** | Soft crescent (closed-up), highlight | Up and relaxed | Small hop, wool lift, mouth open slightly | Pet, completed task |
| **Surprised** | Wide, highlight small | Straight up | Body stretch, legs dangle if held | Grab, sudden wake |
| **Concerned** | Narrow, brows angled in | Back and low | Head low, weight back, mouth flat | Security flag, failed action |
| **Sleepy** | Half-lidded, then closed | Drooped | Slow breath, head sinks, body curls | Evening, idle, quiet hours |
| **Focused** | Steady, slight squint | One forward, one back | Leans toward the task; carries file carefully | Working, carrying |
| **Apologetic** | Half-lidded, glance away | Drooped outward | Small slump, no mouth | Couldn't reach a folder, action failed |

### 2.5 State model

The character is an `Item` with a small, explicit state model. Reactions compose over a
base state rather than replacing it.

**Base states**

| State | Description | Exits to |
|---|---|---|
| `idle` | Breathing, blinking, glancing, small idle business. | walking, sleeping, reacting |
| `walking` | Hop-walk along the ground line, turning at bounds. | idle, reacting, dragging |
| `sleeping` | Curled, slow breath, Zzz particles, one ear listening. | idle (startle), dragging |
| `paused` | Sitting still, eyes open but subdued, small pause charm. | idle |

**Overlay states**

| State | Description |
|---|---|
| `dragging` | Held by the cursor, dangles and swings, legs loose. Highest priority. |
| `reacting` | A short one-shot: surprised, happy, curious, concerned, thinking, apologetic. |
| `working` | Carrying a file sprite to a folder sprite, or inspecting a folder. |
| `waiting` | A persistent approval or security bubble is open; the sheep faces the user. |

**Rules**

- One reaction at a time. Queue at most one; drop the rest rather than stacking.
- A security flag may interrupt idle, walking, sleeping or a reaction, but never a drag.
- A pending approval suppresses autonomous walking and idle business.
- The sheep never sleeps while an approval or security bubble is unresolved.
- Opening the Notebook leashes the sheep: it stays beside the panel and returns to
  wandering only when the panel closes.

### 2.6 Micro-animation layers

The sheep should never be fully still. Layered, low-cost motion keeps it alive.

| Layer | Behaviour | Cap |
|---|---|---|
| **Breath** | Continuous Y-scale 1.00–1.02, ~2.6 s loop, `InOutSine`. | Always, unless calm mode |
| **Blink** | 90–130 ms, every 3–8 s; 8% chance of a double blink. | — |
| **Ear** | Occasional twitch; lags the body on turns. | 1 per 4 s |
| **Glance** | Eyes track the cursor a few pixels, hold, then release. | Every 5–12 s |
| **Weight** | Wool settles/wobbles after landing or turning. | On movement only |
| **Particles** | Dust on landings, Zzz in sleep, a single sparkle on success. | Max 3 Zzz, 6 dust |

**Motion character:** gentle, eased, never snapping. Corporate UI snaps; a living
creature settles. Exaggeration is reserved for reactions, never for idle.

### 2.7 The Bell (permission as a visible object)

The collar is the single source of truth for what the sheep may do. This turns the
abstract permission model in `SECURITY.md` into something the user can read at a glance.

| Level | Bell / charm | Charm glyph | Plain meaning |
|---|---|---|---|
| **Observe** | `slate` enamel charm | Open eye | "I watch and learn. I do nothing." |
| **Suggest** | `wheat` enamel charm | Speech dot | "I offer ideas. You decide." |
| **Approve** | `pasture` enamel charm | Check mark | "I ask before each action." |
| **Automate** | `brass` bell with a soft wheat-to-pasture glow | Loop arrow | "I quietly do low-risk things you've already approved." |

**Accessibility rule:** colour is never the only signal. The charm glyph, its tooltip
and the Notebook label all carry the same meaning. The glow in Automate is a slow 2.4 s
pulse, low contrast, and disabled in calm mode.

**Direct manipulation:** clicking the bell opens the Notebook's Bell page. Hovering for
600 ms shows a small paper tooltip: "Bell: Observe — I only watch."

### 2.8 Props and particles

Props are simple, paper-adjacent, and always legible at 32 DIP.

- **File sprite** — a small paper rectangle with a folded corner and a coloured edge
  stripe by type. No fake text, just two ink rules.
- **Folder sprite** — a manila folder with a tab, ink outline, slightly open mouth.
- **Thought bubble** — a hand-drawn cloud of 5–7 lobes, not a perfect ellipse.
- **Speech bubble** — a paper card with a pointed, slightly curved tail aimed at the
  sheep's head.
- **Dust puff** — three tiny ink/fleece puffs, 300 ms, low opacity.
- **Zzz** — three ink letters, hand-drawn, drifting up at different sizes; never more
  than three on screen.
- **Sparkle** — a single four-point star in wheat, 400 ms, used only for task success.
- **Pause charm** — a tiny paper tag with two ink bars, hanging from the collar while
  watching is paused.

---

## 3. Visual Language

### 3.1 Material direction

**Layered felt + cut paper + ink.** One unifying idea, used with restraint.

- **The sheep is felt** — soft fills, a faint fibre grain, no gloss.
- **Panels are cut paper** — warm flat cards, a soft warm shadow, a slightly irregular
  trim, and ink rules.
- **Outlines and labels are ink** — confident, slightly weighted, hand-drawn.
- **Bubbles and accents are hand-drawn** — uneven paths, imperfect ellipses.

This recalls tactile late-90s desktop software without reproducing it. The modern part
is the restraint: one felt thing, a few paper things, and the desktop in between.

**Texture rule:** texture is an accent, not a default. Paper grain at 3–4% opacity on
panels only. Never texture text, buttons or the sheep's face. Disable grain in high
contrast and low-power modes.

### 3.2 Colour palette

A warm pastoral palette. No corporate blue. Cool tones appear only as quiet "sky"
neutrals for low-stakes information.

| Token | Hex | Role |
|---|---|---|
| `fleece` | `#F7F1E3` | Wool base, paper, the default warm neutral |
| `fleeceShade` | `#E6DAC4` | Wool underside, pressed paper, subtle fills |
| `paper` | `#FBF7EE` | Panel surface, slightly brighter than fleece |
| `paperEdge` | `#E2D5BE` | Panel trim, stitched edge, dividers |
| `ink` | `#2E2A26` | Outlines, primary text, rules |
| `inkSoft` | `#5B544C` | Secondary text, metadata, quiet labels |
| `pasture` | `#6FAE5E` | Primary fill, safe/go, Approve charm |
| `pastureDeep` | `#4E8742` | Primary button fill, strong pastoral text accents |
| `wheat` | `#EFC94C` | Attention, suggestions, Suggest charm |
| `wheatDeep` | `#C9A22F` | Wheat outlines, pressed states |
| `rose` | `#D87A6A` | Caution and security accent |
| `roseDeep` | `#B45C4E` | Security text accents, strong warning fill |
| `slate` | `#8FB3C7` | Observe mode, neutral information |
| `slateDeep` | `#62879C` | Slate outlines, observe text accents |
| `brass` | `#C7953D` | Bell metal, Automate accent |
| `leather` | `#6A4A33` | Collar strap |
| `night` | `#3A4256` | Reserved: dusk panels, sleeping ambience tint |
| `shadow` | `rgba(46,42,38,0.18)` | Warm drop shadows |

**Usage rules**

- Body text is `ink` or `inkSoft` on `fleece`/`paper`. Bright hues are fills, strokes and
  chips — never small text on a light background.
- `pastureDeep`, `roseDeep`, `slateDeep` and `wheatDeep` exist so accents can carry text
  when needed.
- `rose` is a warm caution, not an alarm. Never use pure red, flashing or danger icons.
- Colour-blind safety: pair every meaningful colour with an icon, label or position.
- All body text on paper must meet WCAG AA. No ghost-grey metadata below `inkSoft`
  except non-essential decoration.

### 3.3 Dusk (deferred, directional)

A full dark theme is not part of the first release. The desktop already supplies the
backdrop, and the sheep is unchanged by Windows theme. If panels need to respect dark
mode later, use a **dusk paper** variant — `night`-tinted paper with `fleece` text and
muted `paperEdge` — rather than a black glass theme. Re-validate contrast before use.

### 3.4 Typography

Two voices, deliberately separated so character never costs readability.

| Role | Face | Use | Rules |
|---|---|---|---|
| **Character** | Rounded pixel/blocky display (reference: *Pixelify Sans*, OFL) | Short sheep bubbles, tiny in-character labels, section headings, the Ledger title | Minimum 13 px, integer sizes, max ~24 characters per line. Never long copy. |
| **Body** | Warm rounded humanist sans (reference: *Nunito*, OFL) | Settings, history, permission copy, bubble actions, tooltips | Minimum 12 px; default 15 px; line height 1.45. |

**Fallbacks:** `Segoe UI Variable`, `Segoe UI`, `sans-serif`. Bundle licensed fonts in
`assets/fonts/` with their licences in `assets/licenses/`. If a face is unavailable,
fall back silently; never ship a broken character face.

**The bubble rule:** the pixel face is the sheep's *voice*, not the product's voice.
Short, spoken lines may use it. Anything the user must act on — approval copy, security
detail, settings labels — uses the body face. Long copy in pixel type reads as hostile.

**Numerals:** timestamps in the Ledger use the body face at tabular spacing, not the
pixel face. No all-caps strings longer than two words.

### 3.5 Shape and line

- **Corners are generous and slightly irregular.** Panels: 18–22 px radius with up to
  2 px of hand-trim variance. Bubbles: 14–18 px. Chips: fully rounded.
- **Lines are weighted.** UI outlines are 1.5–2 px ink; art outlines vary 3–4 px at 2x.
  Rules are a single thin ink stroke, not a border around everything.
- **No 2 px sharp rectangles, no uniform 1 px hairlines, no flat sharp cards.** This is
  the instant tell of generic dashboard software.
- **Focus rings are stitched.** A 2 px dashed ink ring offset by 3 px, as if sewn. It
  must remain visible on every surface and never rely on colour alone.
- **Icons** use a 24 px grid, 2 px rounded ink strokes, and the same hand-inked feel.
  No Material or Fluent icon set as-is. A custom set of ten is enough: eye, speech,
  check, loop, folder, file, shield, clock, undo, pause.

### 3.6 Depth and elevation

| Level | Element | Shadow |
|---|---|---|
| 0 | Desktop, sheep on the ground line | Soft contact shadow under the feet only |
| 1 | Bubbles, status charms | `y 2, blur 8`, `shadow` |
| 2 | Notebook, Ledger | `y 4, blur 14`, `shadow` |
| 3 | Petal menu, tooltips | `y 6, blur 18`, `shadow` |

Shadows are warm and diffuse. No inner shadows, no glass, no blur panels, no floating
cards with neon glows. The sheep casts a small elliptical contact shadow, not a drop
shadow around its whole body.

### 3.7 App icon and tray

- **App icon:** the sheep's head-and-wool silhouette in fleece on a rounded ink-outlined
  square, with the brass bell as the only colour accent. Legible at 16 px.
- **Tray icon:** a single-colour ink silhouette on a transparent background. Never use
  the full colour art in the tray.
- **Wordmark:** "eSheep" in the character face, sentence case, with "Shepard" set in the
  body face beside it. No gradient, no 3D bevel, no drop shadow on type.

---

## 4. Motion System

### 4.1 Principles

Adapted from classic animation and tuned for a small idle desktop character.

1. **Squash and stretch** — on landings, grabs and the surprised reaction. Subtle
   (≤10%), never rubbery.
2. **Anticipation** — a lean before walking, a crouch before a happy hop.
3. **Slow in / slow out** — the defining rhythm. Default `InOutQuad`.
4. **Arcs** — hops and the happy reaction travel in arcs, not straight lines.
5. **Secondary action** — ears lag the body on turns; wool settles after a stop; a dust
   puff follows a landing. Never competes with the primary action.
6. **Timing** — gentle by default. Nothing is instant except drag follow.
7. **Exaggeration** — reactions only. Idle and walking stay natural.
8. **Appeal** — the silhouette and face read clearly in every state and at every size.

### 4.2 Timing and easing

| Behaviour | Duration | Easing / notes |
|---|---|---|
| Breath cycle | 2600 ms | `InOutSine`, Y-scale 1.00–1.02 |
| Blink | 110 ms | Fast close/open; interval 3–8 s |
| Glance | 380 ms | `OutCubic`; hold 500–900 ms; release 300 ms |
| Ear twitch | 180 ms | `OutBack`, amplitude ≤8° |
| Turn | 260 ms | `InOutQuad`; ears lag 60 ms |
| Walk step | 310 ms | Small vertical bounce ~3 DIP; 12 fps sprite |
| Walk speed | 44 DIP/s | Pause 0.8–2.4 s between short bouts |
| Sleep onset | 900 ms | Sink and curl; breath slows to 3200 ms |
| Wake startle | 280 ms | Eyes wide, ears up, small hop |
| Drag follow | 0 ms | Direct follow; body lags ~40 ms |
| Dangle swing | Continuous | Damped spring, ~0.85 damping, max ±12° |
| Drop / settle | 420 ms | `OutBack`; squash to 94%, recover |
| Petal menu open | 170 ms | `OutBack`; 18 ms stagger per petal |
| Petal menu close | 120 ms | `InQuad` |
| Bubble in | 210 ms | `OutBack`, scale 0.92→1, opacity 0→1 |
| Bubble out | 150 ms | `InQuad`, slight upward drift |
| Page turn | 260 ms | `InOutCubic`; paper edge leads |
| Ledger row reveal | 160 ms | Opacity only; no perpetual stagger |
| Status charm fold | 220 ms | `OutBack`; collapses bubble to a small charm |

**Readable time:** an info bubble stays at least 2.8 s and at most 12 s. Suggestions
collapse into a wheat note charm after 12 s rather than disappearing unanswered.
Approval and security bubbles never auto-dismiss.

### 4.3 Interrupt and queue rules

| Event | Interrupts | Behaviour |
|---|---|---|
| User grabs sheep | Everything | Cancel walk/idle; dangle; bubbles persist but stop animating |
| Security flag | Idle, walk, sleep, reaction | Concerned face; persistent rose bubble; one alert at a time |
| Approval needed | Idle, walk, sleep | Sheep faces user; autonomous movement stops until answered |
| Pet / click | Idle, walk | Happy reaction; does not interrupt approval |
| Suggestion | Idle, walk | Speech bubble + chips; collapses to a charm after 12 s |
| Notebook open | Walk, idle business | Leash beside the panel; look toward panel |
| Pause watching | Everything except security | Sit, pause charm, no suggestions or automation |
| Fullscreen app | Walking, bubbles | Fade out to 0 (200 ms), pause; resume on exit |
| Low battery | Particles, idle business | Reduce to calm mode, keep essential feedback |

Only one bubble is visible at a time. Queue at most two. Priority: security > approval >
suggestion > info. Never stack a wall of bubbles.

### 4.4 Calm mode and reduced motion

Respect the Windows "Show animations" setting. Offer an explicit **Calm motion** toggle
in the Notebook.

When calm motion is on:

- breathing becomes a static pose;
- walk becomes a smooth glide with no bounce;
- particles are removed;
- reactions shorten to a pose change plus opacity;
- bubbles fade instead of scaling;
- the Automate bell glow becomes a static colour.

State changes must still be perceivable. Calm is quieter, not dead.

### 4.5 Performance budgets

The sheep is a background resident. It must feel free.

| Budget | Target |
|---|---|
| Idle CPU | Below 1% on a typical Windows 11 machine; no continuous timer work beyond low-frequency animation |
| Walking/reactions | 12 fps sprite sheets; procedural motion at display refresh with few properties |
| Drag | 60 fps, no allocations per frame |
| Memory | Keep total UI footprint modest; no duplicated sprite atlases or per-frame canvases |
| Particles | Hard caps: 3 Zzz, 6 dust, 1 sparkle |
| Shields | No live blur, no runtime SVG filters, no drop shadow rendered every frame |
| Off-screen | Pause all animation when the sheep is fully occluded or on a non-visible virtual desktop |
| Battery saver | Drop to calm mode and 15 fps effective sprite rate |

Prefer procedural property animation for idle and sleep, and sprite sheets only for
walking and reactions. Cache the contact shadow as an image; do not render a live
shadow under an animating body.

---

## 5. Interaction Model

### 5.1 The desktop window

The sheep lives in its own transparent, frameless, always-on-top window.

- **Size:** the window covers the sheep plus bubble/menu space only while they are open.
  Default sheep height is 128 DIP; the user may scale it between 64 and 192 DIP.
- **Chrome:** none. No title bar, no resize handle, no visible background.
- **Input:** click-through outside the sheep's body and open bubbles. The sheep must
  never steal clicks from the desktop. When a bubble or petal menu is open, only its
  interactive area captures input.
- **Ground line:** configurable baseline, default the top of the taskbar minus 8 DIP.
  The sheep walks along it and treats it as a ledge. It never walks under the taskbar.
- **Position:** remembered across sessions. Dragging is the primary way to reposition.
- **Multi-monitor:** the sheep can be dragged between monitors; position is remembered
  per monitor. If a monitor disappears, it settles onto the primary display with a small
  landing.
- **DPI:** lay out in device-independent pixels. Ship art and sprites for 1x, 1.5x and
  2x; never rely on runtime upscaling for the face.
- **Taskbar:** no taskbar entry for the companion window. A tray icon provides Pause,
  Notebook, Ledger and Quit.
- **Fullscreen:** detect a fullscreen foreground app and step aside (fade out, pause).
  Return when the user comes back. Never fight a game or presentation for focus.

### 5.2 Direct manipulation

| Gesture | Response |
|---|---|
| **Click the body** | Pet. The sheep looks at the cursor, ears lift, small happy reaction. Repeat within 1.5 s for a second, softer response; never a reward loop. |
| **Click and drag** | Pick up. The sheep dangles, swings from the cursor, and legs hang. Cursor becomes a soft open hand. |
| **Release** | Drop with squash and settle. Position is remembered. A small dust puff on landing. |
| **Nudge a sleeping sheep** | It startles awake (280 ms), then settles and looks at the cursor. |
| **Click the bell** | Open the Notebook at the Bell page. |
| **Hover the bell** | After 600 ms, show a paper tooltip with the current permission in plain words. |
| **Right-click the sheep** | Open the petal menu around the sheep, not a rectangular context menu. |
| **Click a bubble action** | Resolve the prompt; the sheep reacts according to the outcome. |
| **Escape** | Close the top-most bubble, menu or panel. Approval Escape means "Not now", never "Approve". |

**Drag physics:** the body follows with a short lag; the ears and wool trail; the sheep
rotates up to 12° in the direction of motion with a damped return. No elastic band, no
ragdoll, no comic stretching beyond 10%. On release, the sheep lands on the nearest valid
ground line or the drop point if the user places it elsewhere.

**No hidden gestures.** Everything is discoverable through the petal menu, the bell or
the Notebook.

### 5.3 The petal menu

A small radial menu that grows from the sheep's side, like petals. It is deliberately
not a rectangular context menu.

- **Petals:** Notebook, Ledger, Pause/Resume watching, About.
- **Placement:** an arc on the side with more screen space; five or fewer petals; never a
  full circle. If the sheep is near a corner, the arc opens inward.
- **Anatomy:** each petal is a paper disc with an ink icon and a body-face label. The
  label appears on hover/focus; the icon is always visible.
- **Motion:** petals scale out from the sheep with `OutBack`, 18 ms stagger. On close
  they fold back in 120 ms. The sheep looks toward the hovered petal.
- **Keyboard:** the Menu key or Shift+F10 opens the same actions as a vertical paper
  list anchored to the sheep. Arrow keys move, Enter activates, Esc closes.
- **Dismissal:** click outside, Esc, or choosing an action. Opening the menu pauses
  walking.

### 5.4 Communication: bubbles, not balloons

The sheep speaks through hand-drawn thought and speech bubbles above its head. Character
communication never uses system tray balloons.

| Intent | Visual | Lifetime | Resolution |
|---|---|---|---|
| **Info / observation** | Small thought bubble, body face | 4 s, dismissible | Fades; no action |
| **Suggestion** | Paper speech bubble + action chips | 12 s, then folds to a wheat note charm | Yes / Not now; charm reopens it |
| **Approval needed** | Larger bubble, sheep faces user, holds | Until answered | Approve / Not now; cannot auto-dismiss |
| **Security flag** | Concerned face + rose-accented bubble | Until acknowledged; badge persists | Show me / Dismiss; never auto-dismiss |
| **Task running** | Small status charm above the sheep | While running | Silent; detail lives in the Ledger |

**Bubble anatomy**

- Max width 280 DIP; padding 14 DIP; tail aimed at the head, slightly curved.
- Paper fill, ink outline, warm shadow. Slight rotation (-0.5° to 0.5°) to avoid
  sterile precision.
- Header (optional): the sheep's name in the character face, or a tiny status glyph.
- Body: 15 px body face, 1.45 line height, plain language.
- Actions: paper chips, max 3, primary filled `pastureDeep` with fleece text, secondary
  paper with ink text. Never more than one "loud" button.
- A small close "stitch" appears for dismissible bubbles; approval/security do not show
  a passive close, only explicit choices.

**One bubble at a time.** New lower-priority messages wait. A security flag replaces any
current bubble but never loses the approval queue.

### 5.5 Approval flow

Approval is a conversation, not a modal dialog.

1. The sheep stops, faces the user and raises the bubble.
2. The bubble states **what**, **where**, **how many** and **why** in plain language.
3. It shows at most three choices: the action, "Not now", and optionally "Let me choose".
4. The sheep waits. No timeout, no auto-approval, no nudging.
5. On approval, the sheep visibly carries the file sprites to the folder sprite, then
   logs the action in the Ledger. The outcome is shown as a short info bubble.
6. On "Not now", the sheep nods, closes the bubble and returns to idle. The suggestion
   is not repeated unless the user opens the note charm.

If an action fails mid-way, the sheep looks apologetic and says what happened and what
was left untouched. Never blame the user.

### 5.6 Quiet hours, fullscreen and pause

- **Quiet hours** (optional): sheep sleeps, suggestions and sounds are suppressed.
  Security flags still appear, silently, with a persistent badge.
- **Fullscreen** apps: sheep fades away and pauses. Security flags queue; they appear
  when the user returns, never over a game or presentation.
- **Pause watching:** the sheep sits with a pause charm, makes no suggestions and
  performs no automation. Security monitoring may continue if separately enabled.
  Pause must always be one click from the petal menu and the tray.

### 5.7 Keyboard and accessibility

Accessibility is part of the character's honesty, not a compliance afterthought.

- **Keyboard reachability:** all bubbles, petals, settings controls and ledger actions
  are focusable. Tab order follows reading order. Focus uses the stitched ring.
- **Screen reader:** the sheep exposes a label such as "eSheep is idle. Bell: Observe.
  Watching 2 folders." Bubbles expose role, title, body and actions.
- **Pointer targets:** 32 DIP minimum, 44 DIP for primary bubble actions.
- **No hover-only information:** tooltips have keyboard equivalents.
- **Colour independence:** bell glyph + label + Notebook text.
- **Text scaling:** the Notebook reflows to 200% without clipping or horizontal scroll.
- **Calm motion:** see §4.4. Follow the OS preference on first run.
- **High contrast:** remove paper grain, thicken outlines to 2 px, use solid fills and
  keep the bell glyph. The sheep's ink outline must survive a high-contrast desktop.
- **Captions:** any meaningful sound has a visual counterpart (bubble, badge or pose).
- **No timed approval.** Users who need more time are never punished.

---

## 6. Screen Intent

Creative intent only. Each surface earns its existence. No screen is built yet.

### 6.1 The sheep — the desktop companion (`Sheep.qml`)

This is roughly 95% of the product. A single transparent, frameless, always-on-top
window containing only the sheep, its transient bubbles and its petal menu.

- Transparent background; the desktop shows through.
- Always on top, but never intercepting input outside the sheep body and open UI.
- Anchored to the ground line; turns at screen bounds; respects the taskbar.
- The window is as small as the sheep needs. No chrome, no title bar, no resize handle.
- The sheep is the window.

**Feel:** a living thing on the desktop, not an application you open.

### 6.2 The Notebook — Settings (`Settings.qml`)

**Not a dashboard.** A modest paper panel that opens beside the sheep, paginated like a
small notebook with stitched tabbed edges. The user is configuring a gentle assistant,
not administering software.

**Anatomy**

- Size: 640 × 520 DIP default; max 720 × 600. Opens next to the sheep, clamped to the
  active screen. The sheep remains visible and turns toward the panel.
- Non-modal. No dimmed backdrop. The desktop stays usable; the sheep stays present.
- Left edge: five paper tabs, each with an ink icon and label. Active tab lifts 2 DIP
  and gains a thin ink rule.
- Header: page title in the character face, one plain-language line beneath in body copy.
- Body: paper cards, ink rules, generous space. No tiles, no badges, no KPI numbers.
- Footer: a quiet status line — "Watching 2 folders · Bell: Observe."
- Close: a folded dog-ear in the top-right corner plus Esc. Tooltip: "Close".
- Transition: the panel unfolds from the sheep with a 260 ms paper turn. No slide-over,
  no bottom sheet, no full-screen takeover.

**Pages**

| Tab | Title | Contents |
|---|---|---|
| **The Fold** | Folders I may watch | A short list of folders, each with path, last activity and a remove action. "Add a folder" opens the native folder picker. A quiet note: "I only look where you point me." |
| **The Bell** | What I may do | The four permission levels as a vertical set of paper cards, not a dropdown. Each shows the charm glyph, name, a plain sentence and an example. The current level is visibly selected. Changing it previews the new charm on the sheep immediately. Default: Observe. |
| **Temperament** | How eager I am | A three-stop stitched slider: "seldom" / "sometimes" / "often". Quiet hours toggle and time range. Sound toggle and volume. Calm motion. Launch at startup. Step aside during fullscreen apps. |
| **What I've learned** | My notes on you | Learned preferences as editable paper slips: pattern, predicted destination, confidence in words ("guessing", "pretty sure", "sure"), edit and forget actions. A "forget everything" action with a calm confirmation. No percentages presented as authority. |
| **About** | About your sheep | Optional name field, version, privacy statement, open-source licences, quit. A small line: "I live on your computer. Nothing about you leaves it." |

**Tone in settings:** first person from the sheep in headings and notes, second person
in instructions. Plain, warm, finite. No "advanced" junk drawer.

### 6.3 The Ledger — Activity History (`ActivityHistory.qml`)

A journal of what the sheep did and learned, styled as a hand-kept logbook.

**Anatomy**

- Size: 680 × 560 DIP default; same paper panel language as the Notebook.
- Header: "The Ledger" in the character face; a quiet subtitle, "Everything I've done,
  and everything I've noticed."
- Filter tabs: All, Actions, Learning, Security. Paper tabs, not pill filters.
- Entries grouped by day with a handwritten-feeling date rule.
- Each entry: time in the left margin, a category stamp/icon, a plain-language title,
  optional detail, and an **Undo** action where supported.
- Reversible actions show Undo. Irreversible actions are marked plainly ("cannot be
  undone") and were never silent in the first place.
- Security entries use a rose stamp and calm language; no red walls, no alarms.
- Empty state: a small sleeping-sheep doodle and "Nothing yet. I'll keep an eye on
  things."
- No graphs, no metrics, no "productivity score", no streaks. This is an account of
  behaviour, not a performance review.

**Sample entries**

- "Moved 3 PDFs from Downloads to Documents · Undo"
- "Learned you keep screenshots in Pictures/Screenshots · Edit"
- "Checked a download before it ran · Show me"
- "Watched 4 folders · no changes"

**Feel:** an open, honest log you can audit. The opposite of a black box. The user should
trust the sheep more after reading it, not less.

### 6.4 First ten minutes

There is no multi-step wizard. The sheep introduces itself in four small beats.

1. **Arrival.** The sheep drops onto the desktop with a dust puff, looks around, blinks.
2. **Hello.** A short bubble: "hello. i'm your sheep. i help look after this computer."
   One action: "hello".
3. **The Fold.** "where should i start? i'll only look where you say." Default option:
   "Watch Downloads" (Observe only). Secondary: "Choose a folder". Tertiary: "Not yet".
4. **The Bell.** The sheep turns to show the collar. "this is my bell. while it's blue,
   i only watch." One action: "got it".

Then the bubble folds away and the sheep idles. No tour, no checklist, no confetti. The
Notebook and Ledger are available from the petal menu when the user is ready.

**Defaults on first run:** permission Observe; no automation; sound at a low volume or
off; calm motion follows the OS setting; no folders watched until the user chooses one.

### 6.5 System states

| Situation | Character and UI |
|---|---|
| **Nothing to report** | Sheep idles; no badge, no bubble. Silence is a feature. |
| **Scanning** | Sheep peers into a folder sprite; thought bubble "looking…"; no progress bar. A subtle status charm if it takes longer than 8 s. |
| **Suggestion pending** | Bubble with chips; after 12 s folds into a wheat note charm above the sheep. |
| **Waiting for approval** | Sheep faces the user; persistent bubble; walking suspended. |
| **Working / carrying** | File sprite carried to folder sprite; small dust on arrival; no modal. |
| **Success** | One sparkle, a small hop, then an info bubble. Never confetti or a persistent badge. |
| **Failure** | Apologetic face; plain explanation of what failed and what was untouched; a "try again" chip only if safe. |
| **Paused** | Sitting pose, pause charm; suggestions and automation off; security still visible if enabled. |
| **No permission** | Sheep sits beside a closed folder sprite; "I can't reach that folder. Want to choose another?" |
| **Fullscreen / quiet hours** | Sheep fades out or sleeps; no bubbles except persistent security when the user returns. |

### 6.6 Tray and fallback

The tray is a fallback, not the character's voice.

- Tray menu: Pause/Resume, Notebook, Ledger, About, Quit.
- Tray icon reflects paused state with a small slash, not a colour change alone.
- If the sheep is off-screen or hidden by a fullscreen app, a persistent security flag
  may use a Windows toast as a fallback. Normal suggestions never do.
- No tray balloon tips for character messages.

---

## 7. Voice and Copy

### 7.1 Voice principles

- **Plain over clever.** Say what happened and what happens next.
- **Short.** One idea per bubble. No paragraph notifications.
- **Warm, not cute.** The sheep is gentle, not a children's cartoon.
- **Honest about uncertainty.** "I think", "I'm not sure", "I couldn't" are allowed.
- **No exclamation marks.** No "Oops!", no "Great job!", no "Yay!".
- **No blame.** Failures belong to the situation, not the user.
- **No anthropomorphic overreach.** The sheep does not have feelings about your files.

### 7.2 Two voices

| Voice | Where | Example |
|---|---|---|
| **Character** | The sheep's bubbles and in-character headings | "found 3 pdfs in downloads. file them with the others?" |
| **Product** | Settings labels, buttons, errors, accessibility labels | "Folders I may watch" · "Choose a folder" · "Couldn't reach this folder." |

Character copy may use lower-case and the pixel face for very short lines. Product copy
uses sentence case and the body face. Never mix the two inside one sentence.

### 7.3 Copy deck

| Situation | Copy |
|---|---|
| First hello | "hello. i'm your sheep. i help look after this computer." |
| Ask for a folder | "where should i start? i'll only look where you say." |
| Explain the bell | "this is my bell. while it's blue, i only watch." |
| Suggestion | "3 new PDFs in Downloads. shall I file them under Documents?" |
| Suggestion actions | "File them" · "Not now" |
| Learned pattern | "i noticed you always move screenshots to Pictures. remember that?" |
| Approval | "Move 3 PDFs from Downloads to Documents? I won't touch anything else." |
| Approval actions | "Move them" · "Not now" · "Let me choose" |
| Success | "done. three pdfs are in Documents." |
| Failure | "I couldn't move the last file. The other two are safe in Documents." |
| Security flag | "this download can run programs. i'd rather you check it first." |
| Security actions | "Show me" · "Dismiss" |
| Paused | "resting my eyes. i'll stop suggesting things for now." |
| Empty ledger | "nothing yet. i'll keep an eye on things." |
| No folders | "i'm not watching anywhere yet. want to choose a folder?" |
| Quiet hours | "it's late. i'll keep quiet unless something needs you." |
| Forget memory | "forget everything i've learned? this can't be undone." |
| About privacy | "I live on your computer. Nothing about you leaves it." |

### 7.4 Forbidden copy

- "Great job!", "Awesome!", "You're all set!", "Let's get started!"
- "AI-powered", "smart assistant", "intelligent automation", "productivity".
- "Oops", "Uh oh", "Whoops".
- "We" when the sheep means itself. Use "I" or "the sheep".
- Threat language: "virus", "infected", "dangerous" unless a trusted engine supports it.
- Fake urgency: "Act now", "Don't miss out", countdowns.
- Any sentence longer than two lines in a bubble.

---

## 8. Sound Direction

Sparse, tactile, opt-in. Sound reinforces the craft material, not the digital one.

| Event | Sound |
|---|---|
| Footsteps | Soft pitter-patter, very quiet, short |
| Drop / land | A soft "thunk" |
| Happy reaction | A tiny bell ding |
| Notification | One warm chime, distinct per intent |
| Sleep | A faint snore, occasional, never looping |
| Security flag | A gentle, non-alarming alert tone — not a klaxon |
| Page turn | A soft paper rustle |

**Rules**

- No background music, ever. The desktop is silent unless something happens.
- Default volume low (about 25%) or off; all sound is muteable in one place.
- The sheep's "baa" is rare, short and soft. A personality beat, not a button sound.
- Respect quiet hours, fullscreen apps and the system mute state.
- Every meaningful sound has a visual counterpart for deaf and hard-of-hearing users.
- Assets live in `assets/sounds/`; normalise loudness and keep files small.

---

## 9. Implementation Guidance (for later)

### 9.1 Asset manifest

```
assets/
├── sheep/
│   ├── idle/          # procedural parts: body, head, ears, eyes, collar, bell, patch
│   ├── walking/       # walk_left_8f@2x.png + walk_left.json (12 fps, loop)
│   ├── sleeping/      # sleep pose parts + zzz sprite
│   └── reactions/     # surprised_10f, happy_8f, curious_6f, concerned_6f,
│                      # thinking_8f, apologetic_6f (24 fps, one-shot)
├── icons/             # 24 px SVG line icons + tray 16/32/48/256
├── fonts/             # licensed character + body faces (OFL)
├── licenses/          # font and sound licences
└── sounds/            # short OGG/WAV effects
```

**Art specification**

- Reference canvas: 256 × 256 px at 2x for a 128 DIP sheep; export 1x and 1.5x as needed.
- Sprite sheets: power-of-two atlas, consistent frame size, JSON metadata for frame
  timing. Walk is 8 frames at 12 fps; reactions 6–10 frames at 24 fps.
- Palette-limit the character to the tokens in §3.2 plus one shadow tone. No gradients.
- Keep the ink outline on its own layer where possible so high contrast can thicken it.
- Design and test at 64, 96, 128 and 192 DIP on both light and busy wallpapers.
- Paper grain: a single 256 px tile at 3–4% opacity. No visible seams at 200% scaling.

### 9.2 QML file map

```
src/ui/
├── Sheep.qml                 # companion window: body, bubbles, petal menu, drag
├── Settings.qml              # The Notebook
├── ActivityHistory.qml       # The Ledger
└── components/
    ├── Theme.qml             # singleton tokens (colour, type, spacing, motion)
    ├── SheepBody.qml         # art assembly + state poses
    ├── SheepFace.qml         # eyes, ears, mouth, glances, blinks
    ├── Collar.qml            # strap, bell, charm glyph, permission binding
    ├── Bubble.qml            # thought/speech bubble, tail, actions, fold to charm
    ├── PetalMenu.qml         # radial paper menu + keyboard list fallback
    ├── PaperPanel.qml        # shared panel shell, trim, shadow, dog-ear close
    ├── NotebookTabs.qml      # stitched left-edge tabs
    ├── StitchedSlider.qml    # three-stop temperament control
    ├── LedgerRow.qml         # entry, stamp, undo, irreversible marker
    ├── FileSprite.qml        # carried file and folder props
    └── Particles.qml         # dust, Zzz, sparkle with hard caps
```

No screen code is written yet. This map exists so the eventual implementation has one
obvious home for each idea.

### 9.3 Proposed backend contract

These are the frontend's expectations, to be agreed with the backend before screen work.
They are not implemented here.

| Property / signal | Type | Purpose |
|---|---|---|
| `sheepState` | enum: Idle, Walking, Sleeping, Dragging, Reacting, Working, Waiting | Drives poses and transitions |
| `facing` | enum: Left, Right | Body flip and eye direction |
| `position` | `QPointF` | Ground-line position in DIP |
| `groundLine` | real | Taskbar-aware baseline |
| `permissionLevel` | enum: Observe, Suggest, Approve, Automate | Bell and charm binding |
| `paused` | bool | Pause charm and behaviour suppression |
| `fullscreenActive` | bool | Step-aside behaviour |
| `pendingPrompt` | variant map: id, kind, title, body, actions, detail | One active bubble |
| `promptQueue` | list model (max 2) | Priority queue |
| `promptRequested(prompt)` | signal | Show a bubble |
| `promptResolved(id, action)` | signal | User choice |
| `actionCompleted(event)` | signal | Sparkle, info bubble, Ledger entry |
| `learningUpdated(pattern)` | signal | Wheat note charm, Ledger learning entry |
| `securityFlagged(alert)` | signal | Concerned face, persistent rose bubble |
| `foldersChanged()` | signal | Fold page and status line |
| `permissionChanged(level)` | signal | Collar preview and status |
| `foldersModel` | `QAbstractListModel` | Watched folders |
| `ledgerModel` | `QAbstractListModel` | Activity entries, category, undoable |
| `learnedModel` | `QAbstractListModel` | Learned preferences, confidence |
| `setPermission(level)` | slot | From Notebook |
| `setPaused(bool)` | slot | From menu/tray |
| `resolvePrompt(id, action)` | slot | From bubble |
| `undoAction(id)` | slot | From Ledger |

The UI must remain usable if the backend returns partial data. No spinner should ever
replace the sheep.

### 9.4 Design tokens (proposed `Theme.qml`)

```qml
pragma Singleton
import QtQuick

QtObject {
    // Colour
    readonly property color fleece: "#F7F1E3"
    readonly property color fleeceShade: "#E6DAC4"
    readonly property color paper: "#FBF7EE"
    readonly property color paperEdge: "#E2D5BE"
    readonly property color ink: "#2E2A26"
    readonly property color inkSoft: "#5B544C"
    readonly property color pasture: "#6FAE5E"
    readonly property color pastureDeep: "#4E8742"
    readonly property color wheat: "#EFC94C"
    readonly property color wheatDeep: "#C9A22F"
    readonly property color rose: "#D87A6A"
    readonly property color roseDeep: "#B45C4E"
    readonly property color slate: "#8FB3C7"
    readonly property color slateDeep: "#62879C"
    readonly property color brass: "#C7953D"
    readonly property color leather: "#6A4A33"
    readonly property color night: "#3A4256"

    // Shape and space
    readonly property int radiusPanel: 20
    readonly property int radiusBubble: 16
    readonly property int strokeInk: 2
    readonly property int space1: 4
    readonly property int space2: 8
    readonly property int space3: 12
    readonly property int space4: 16
    readonly property int space6: 24
    readonly property int space8: 32

    // Type
    readonly property string fontCharacter: "Pixelify Sans"
    readonly property string fontBody: "Nunito"
    readonly property int bodySize: 15
    readonly property int smallSize: 12
    readonly property int displaySize: 20

    // Motion (ms)
    readonly property int durBreath: 2600
    readonly property int durBlink: 110
    readonly property int durTurn: 260
    readonly property int durDrop: 420
    readonly property int durBubbleIn: 210
    readonly property int durBubbleOut: 150
    readonly property int durMenu: 170
    readonly property int durPage: 260
}
```

### 9.5 Frontend build order (when approved)

1. `Theme.qml` and the paper/felt primitives.
2. `SheepBody` + `SheepFace` + `Collar`, static at 64/128/192 DIP on busy wallpapers.
3. The `Sheep.qml` window: idle, blink, breath, drag, drop, ground line.
4. Walk and sleep, then the reaction sheet.
5. `Bubble.qml` and the petal menu, including keyboard fallback.
6. First-run four beats.
7. The Notebook, then the Ledger.
8. Sound, calm mode, high-contrast pass, performance pass.

Do not build screens until this direction and the backend contract are agreed.

### 9.6 Platform notes and risks

| Risk | Direction |
|---|---|
| **Click-through on a transparent window** | Verify the Windows input region behaviour early; the sheep must never block desktop clicks outside its body. |
| **Fullscreen detection** | Confirm a reliable signal from the backend; never poll aggressively. |
| **High-DPI art** | Ship 1x/1.5x/2x; test at 100–250% scaling. Do not upscale the face. |
| **Font licensing** | Use OFL faces, bundle licences, and test fallback metrics before layout is fixed. |
| **Sprite vs procedural** | Keep idle/sleep procedural; walking and reactions sprite-based. Avoid animating live shadows or blur. |
| **Colour-only permission** | Charm glyph and text are mandatory. Test with colour-blind simulation. |
| **Over-animation** | Enforce calm mode and particle caps. The sheep should feel alive, not busy. |
| **Notification fallback** | The tray exists for access, not for character chatter. Toasts only for persistent security when the sheep is hidden. |

---

## 10. What We Are Not Doing

- No AI chatbot input box. The sheep is not a conversational agent you type at.
- No corporate SaaS dashboard, metric tiles, KPI charts or productivity scores.
- No corporate blue, flat sharp cards or uniform hairline borders.
- No glassmorphism, neumorphism overload or generic blur panels.
- No mobile-app layout: no bottom sheets, tab bars or hamburger drawers.
- No system-tray balloon spam for character communication.
- No sterile sci-fi chrome, neon or dark-glow futurism.
- No skeuomorphism overload — felt and paper are accents, not a texture on every surface.
- No scary red error walls. Warnings are warm, calm and explanatory.
- No copying Microsoft's original eSheep artwork or interface.
- No congratulatory, chirpy or self-promotional copy.
- No decorative mascot bolted onto a utility. The sheep is the product.

---

## 11. Success Criteria

The direction is working when a first-time user, with no instructions:

1. Immediately understands it is a little sheep living on their desktop.
2. Tries to drag it, and is delighted when it dangles and bounces.
3. Notices the bell charm change when they raise a permission, and intuits its meaning.
4. Reads a bubble as the sheep talking to them, not as a system notification.
5. Trusts it more after opening the Ledger, not less.

A second test, specific to this direction:

6. After ten minutes, they can answer "what is it allowed to do?" and "what has it
   learned?" without opening a manual.

If any of these fail, the direction has slipped toward "generic utility with a mascot
sticker" — the one thing this product must not become.

---

## 12. Review Checklist

Use this when reviewing any future screen, asset or line of copy.

- [ ] Does the sheep remain the primary visual element?
- [ ] Is the silhouette readable at 64 DIP?
- [ ] Are felt, paper and ink used with restraint?
- [ ] Is every colour reinforced by a shape, label or position?
- [ ] Does the motion ease, or does it snap like enterprise UI?
- [ ] Is there exactly one bubble, with a clear priority?
- [ ] Is the current permission visible in the bell and stated in words?
- [ ] Can the user undo, inspect or forget what the sheep learned?
- [ ] Is the copy plain, short and free of exclamation marks?
- [ ] Does the screen work at 200% text scaling and in high contrast?
- [ ] Does it avoid metrics, tiles, charts, chatbot fields and mobile patterns?
- [ ] Would a calm person welcome this interruption?

---

## 13. Open Decisions

These should be settled before or during the first frontend spike.

1. **Character art pipeline:** layered raster parts with procedural transforms, or
   vector parts with QML transforms? Recommendation: raster parts at 2x for the body
   and face, sprite sheets for walk/reactions.
2. **Fonts:** confirm the licensed character and body faces; do not design layouts
   around faces that may not ship.
3. **Charm glyphs:** approve the four permission glyphs (eye, speech dot, check, loop)
   and test them at 16 DIP.
4. **Name:** confirm that the sheep is unnamed by default and nameable in About.
5. **Petal count:** confirm the four actions and whether Pause lives on the menu or only
   in the tray.
6. **Suggestion expiry:** confirm the 12 s fold-to-charm behaviour and where the charm
   sits so it never obscures the face.
7. **Sound default:** confirm low volume versus muted on first run.
8. **Dusk:** confirm that a Windows dark theme does not require a dark panel in v1.
9. **Drag boundaries:** confirm whether the sheep may be dropped anywhere or only on a
   ground line.
10. **Naming of "The Fold":** confirm it reads clearly to non-shepherds; keep the plain
    subtitle regardless.

---

**eSheep Shepard — a small felt guardian that makes your desktop feel looked after.**
