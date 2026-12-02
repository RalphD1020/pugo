# Pugo — concept index

See also: [UX](./ux.md), [web](./web.md), [assets](../reference/assets.md), [invariants](../../spec/invariants.md)

Pugo is a cozy modular mechanical construction and idle automation game for the desktop: the arrangement of visible, interoperable mechanisms on a side-on 2D grid determines what the Workshop accomplishes. **The player's machine is the companion; Pugo the quail is its signature character, not a pet that needs care.** A project can be a toy, a small personal instrument (a clock, a clicker, a focus timer), or both. Casual players place, connect and watch prepared mechanisms; advanced players inspect, replace and compose them. Both use the same Parts, grid, connection rules and physics.

## Story

Pugo, a Junior Executive Desk Bird at Peck & Co., needs to automate his job before somebody else does. Learning to automate sounds like work, so he outsources it to the player and takes professional credit for the results; his main operational contribution is dropping eggs. The game always celebrates the player's ingenuity, while Pugo doubts it, encourages it once it saves him work, and finally attributes it to his supervision ([NARRATIVE-001](../../spec/invariants.md#narrative-001)). Pugo is the only character: he treats pressing a button as a professional discipline and believes he is teaching a masterclass. System Messages, the game's own sincere voice in the shared banner, explain plainly what happened and credit the player; the comedy comes from the contrast with Pugo. The game is always happy for the player; Pugo is always happy for himself.

First lessons are Device introductions: the player plays with a finished little machine, sees what moved, gets a satisfying stamp, and watches Pugo straighten his feathers. Building and automating come next.

## Progression

Devices are organized by what they accomplish, not how they operate: counting, timekeeping, transportation, lifting and energy, kinetic art, and sound, with computation and instrumentation growing out of them. A new Project starts with one of six starter Devices (Little Clicker, Little Timer, Little Journey, Little Lift, Little Automaton or Little Chime) already connected to the master egg loop through an egg-powered turnstile. The turnstile is shared infrastructure outside the Device: it supplies work, and only the Device's completed function earns.

Every Device family follows **Interact → Automate → Improve → Integrate → Reimagine**: make something work by hand, make it work by itself, make it work better, make something else work, then make everything work together. Upgrades are real changes to the assembly (a register stage, a threshold output, a transmission), never invisible stat bumps. Manual play stays available after automation. Live controls, such as a counter's rotary reset knob, never ask for confirmation ([LIVE-001](../../spec/invariants.md#live-001)).

The Workshop itself is part of the progression: over weeks it grows from one little machine into a collection, then an organized Workshop with routed transmission and functional areas, then a living system that shares power, timing, information and payloads. Players may name neighborhoods (production, power, a display garden), but these are labels only; nothing is zoned, scored or bonused ([KNOLL-001](../../spec/invariants.md#knoll-001)).

Lessons teach a mechanic; challenges ask the player to solve a problem with it and accept any valid solution. Both are optional, isolated scenarios defined as configuration of the real game, and neither gates what a Project can build ([LESSON-001](../../spec/invariants.md#lesson-001)). Owning a collection makes everything in it available to build right away.

## Every creation has a history

Machines keep their own records: lifetime Eggbucks, outcomes by hand versus automatic, egg journeys, broken and stuck eggs. A Workshop Journal on the home screen keeps the player's lifetime records across every world, with Pugo's labels ("Unscheduled omelettes"). Records celebrate; they never become chores, streaks or rankings ([STAT-001](../../spec/invariants.md#stat-001)). Helping improve Pugo with anonymous gameplay statistics is optional and never includes private content ([ANALYTICS-001](../../spec/invariants.md#analytics-001)).

## Pugo, achievements and wardrobe

Pugo is the app's mascot and self-important supervisor; the machines stay the companions. His reactions (surprise, then an abrupt return to professional composure; pride; mild concern at a cracked egg) come from one presentation director that never delays the machine or the player ([AVATAR-001](../../spec/invariants.md#avatar-001)). Motion can be Standard, Gentle or Minimal, Quiet mode keeps him from reacting unprompted, and he can be hidden. Achievements, the Inventor's Catalog and Workshop Completion are permanent across every workshop, and some earn Pugo cosmetics such as a recruit ribbon or executive spectacles that change nothing about how machines work ([ACH-001](../../spec/invariants.md#ach-001)).

New powered machines start with empty reserves and come alive once the egg cycle or a winding key fills them ([ENERGY-001](../../spec/invariants.md#energy-001)).

## Visible building blocks

A Device is not an appliance in a box. It is a visible, organized collection of Parts and Components whose arrangement does its job, outlined by a border derived from the space its mechanisms occupy and sweep, with openings where other machines connect ([HOUSING-001](../../spec/invariants.md#housing-001)). Every Part has one mechanical responsibility, every Component one reusable responsibility, and every Device one productive purpose. Combined behaviors come from connecting single-purpose Devices: a bell that rings after ten deliveries is a delivery machine, a counter's threshold and a chime, not a new kind of Device ([DEVICE-001](../../spec/invariants.md#device-001)).

Parts come in finite, engineered variants, and within a family the size of a variant shows what it can do: a heavier weight is bigger, a longer lever has more reach, a larger gear changes the ratio. Players choose and replace variants; they never stretch a Part or type in its physics. Connections succeed only when shape, motion, load and direction actually match, so a rotating shaft cannot push a button without a converter.

Every Component starts from an optimized default; curated templates and a few labelled alternatives cover most needs. Players can save their own Assemblies, Components and Devices to a personal toolbox. Custom definitions go at most as deep as composing functional mechanisms and the six Circuit Logic primitives, never bit-level circuits, and a player can switch any Component back to the default or to their saved template at will ([ABSTRACTION-001](../../spec/invariants.md#abstraction-001)).

## Eggbucks

Eggbucks are each workshop's own currency. A new Project starts at zero, and only working Devices earn: a Little Clicker's committed count, a successful catch in Little Journey. Pressing by hand and automatic pressing earn the same, and resetting the counter's display never takes earnings back. Turnstiles, gears, springs, extra Parts and bigger footprints earn nothing by themselves; repeating identical machines brings diminishing returns, so branching out pays better than duplicating ([ECON-001](../../spec/invariants.md#econ-001)). The balance sits in the top-right of the project screen. What you know (lessons completed, collections owned) belongs to your account. What a workshop can build (technology it paid for, machinery it bought) belongs to that workshop. Purchases are final; equipment you remove goes back to the workshop's inventory to reuse.

Machines that power or automate a Device stay outside its border, connected through open integration points ([DEVICE-001](../../spec/invariants.md#device-001)).

## Loop

**Arrange → Connect → Decorate → Preview → Use / Watch → Collect.** No technical knowledge is needed to enjoy any normal piece; engineering detail is inspectable, never compulsory.

## Vocabulary

| Term      | Meaning                                                                                                           |
| --------- | ----------------------------------------------------------------------------------------------------------------- |
| Part      | Placeable mechanism with one mechanical responsibility, finite engineered variants and typed ports                |
| Assembly  | Any arrangement of Parts, Components and Assemblies; naming one grants no function, physics or earnings           |
| Component | Assembly qualified for one reusable mechanical responsibility; official or player-made; not a separate simulation |
| Device    | Visible assembly qualified for one productive purpose (clock, clicker, articulated flower). Never "Invention"     |
| Project   | One persistent run: its Devices, shared infrastructure and history; never reset, only archived or deleted         |
| Toolkit   | The player's personal toolbox of saved Assemblies, Components and Devices (designs only, never history)           |

## Fixed product decisions

- One primary egg or marble renews all sustained powered motion. Manual-only toys are valid; nothing runs on a hidden free power source.
- Machine time is simulated ticks only; the host clock never enters machine logic. A live Project never runs faster than real time.
- One deterministic simulation; Godot presents committed state and never decides outcomes.
- The 12 g, 24 × 30 mm master egg calibrates everything: a 36 mm macro cell of 3 mm fine cells for building, true physical scale for motion. Placement snaps to the grid; falling, rolling and turning never do ([SIM-001](../../spec/invariants.md#sim-001)).
- One active run at a time, and it keeps going while Pugo is closed until the player pauses it ([RUN-001](../../spec/invariants.md#run-001)). Building and changing the machine works while it runs or is paused, and undo is a new edit rather than a rewind ([EDIT-001](../../spec/invariants.md#edit-001)). Every Project keeps a complete, replayable history ([SAVE-GEN-001](../../spec/invariants.md#save-gen-001)).
- Work comes from two declared sources: the egg cycle, which Pugo renews, and bounded winding by hand, which can fill a reserve but never refill itself. Automation spends what those sources supply and never makes work from nothing ([ENERGY-001](../../spec/invariants.md#energy-001)). Mechanisms are textbook ideal models ([MODEL-001](../../spec/invariants.md#model-001)).
- Automation scales in recognizable steps: from a manual click, to a passive mechanism, to a powered machine that keeps clicking for you.
- An egg can crack. That fails a journey, not the run: the egg is replaced and the rest of the machine keeps going.
- Only three authored illustrations exist: Pugo, the egg and the marble (ART-001). Everything else is procedural miniature-toy geometry ([UX](./ux.md#game-art-direction)).
- First release (MVP-0): free, itch.io browser build, desktop and mobile browsers both mandatory. No login wall, tutorial wall or payment.
- Implementation order: game functionality first, then lessons one at a time, then the local end-to-end gate, then hosted services, then the itch.io open beta. Account Projects become server-authoritative: the same C++ core runs on the server (Vercel) as WebAssembly and decides every committed outcome, while the client predicts locally so interaction stays instant ([SERVER-001](../../spec/invariants.md#server-001)). Until the local gate is accepted, every hosted service (accounts, persistence, time authority, jobs, caching, analytics, payments) is a typed port whose local adapter runs the same pipeline: no provider SDKs, credentials or network calls.
- Play immediately, no account needed: guests get the real free game with temporarily saved Projects, and creating a free account later keeps those Projects and their progress. Projects played offline can always be kept as designs, and any design can be exported ([SERVER-001](../../spec/invariants.md#server-001)).
- Pugo is meant to be left running for hours or months. It spends computer resources in proportion to the mechanical work actually happening, stays smooth when visible but unfocused, and never pauses because the window lost focus, closed or went to sleep ([RUN-001](../../spec/invariants.md#run-001)).
- Manual and automatic inputs drive the same simulation operation; an accepted input is never silently dropped, and a full buffer never fabricates an outcome ([INPUT-001](../../spec/invariants.md#input-001)).
- Platform continuity: Pugo owns player identity, not the distribution channel. A permanent internal account ID owns all player data, and provider identities (Clerk now, a verified Steam identity later) only map to it. Every client (itch.io, first-party Play, future native) uses one versioned application API and one save format.

## Starter Devices (MVP-0 slice)

The first slice qualifies four Devices through L01: Little Clicker first (the reference for the whole architecture), Little Journey, Little Automaton in its bloom appearance (the second starter, proving the Device model is reusable) and Morning Clock. Each goes through command → validated state → simulation tick → Godot projection → local save → reopen before the next begins. The other starters come after L01.

Built so far: the starter world, Little Clicker, Little Journey and Blank templates, and the first lesson, L01 "Hello, Pugo!" ([LESSON-001](../../spec/invariants.md#lesson-001)). Today these are reduced single Parts rather than visible Part-level assemblies, and edits require a paused run; both are scheduled changes. How the core implements this is in the [core reference](../reference/core.md).
