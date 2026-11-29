/**
 * Every string, path, and metadata color the website shows, in one place.
 * Titles are sentence case; vocabulary follows the game (Device, piece,
 * Toolkit), never engineering jargon.
 *
 * @see ../../../../docs/concepts/web.md
 * @see ../../../../docs/concepts/ux.md
 */

export const SiteName = "Pugo";

/** Must match `globals.css` tokens, `favicon.svg`, and `site.webmanifest`. */
export const SiteTheme = {
  background: "#f6f1e4",
  themeColor: "#f6f1e4",
} as const;

export const SitePath = {
  home: "/",
  play: "/play",
  howToPlay: "/how-to-play",
  about: "/about",
} as const;

/**
 * The mascot is the shipped game sprite, served as a byte-identical copy
 * (`brand.test.ts` holds the two together).
 */
export const SiteMascot = {
  src: "/pugo.png",
  width: 512,
  height: 512,
} as const;

/** The product loop, in order (Arrange → Connect → Decorate → Preview → Watch → Collect). */
export const SiteLoop = [
  {
    name: "Arrange",
    body: "Place pieces on the grid. Each one shows exactly where it fits.",
  },
  {
    name: "Connect",
    body: "Bring edges together. The connection is named before you commit.",
  },
  {
    name: "Decorate",
    body: "Pick a calm style. Decoration never changes how the machine runs.",
  },
  {
    name: "Preview",
    body: "See the path first. Every change can be undone.",
  },
  {
    name: "Watch",
    body: "An egg or a marble sets it moving. Every motion is the real machine.",
  },
  {
    name: "Collect",
    body: "Save the pieces you love to your Toolkit and use them again.",
  },
] as const;

export const SiteCopy = {
  description:
    "Pugo is a cozy machine builder for the browser: arrange paper-cut pieces on a grid, connect them, and watch your little machine work.",
  tagline: "Build a little machine. Watch it work.",
  homeLead:
    "Arrange a miniature clockwork box as easily as organizing a drawer. Connect ramps, gears and catches, then let an egg or a marble set it in motion. No engineering knowledge needed.",
  mascotAlt:
    "Pugo, a round blue quail with a curled crest, sitting in a paper nest",
  mascotCaption:
    "Pugo the quail keeps your machine company. No feeding, no chores.",
  loopTitle: "How a machine comes together",
  playCta: "Play Pugo",
  play: "Play",
  howToPlay: "How to play",
  about: "About",
  primaryNav: "Primary",
  skipToContent: "Skip to content",
  community: "Community",
  discord: "Discord",
  patreon: "Patreon",
  itch: "Also on itch.io",
  comingLater: "Coming later",
  opensInNewTab: "(opens in a new tab)",
  playOpeningTitle: "Opening Pugo",
  playOpeningBody:
    "Taking you to the game. If nothing happens, use the button below.",
  /** Said when the hop leaves this site, so arriving elsewhere is no surprise. */
  playOpeningBodyItch:
    "Taking you to the published build on itch.io. If nothing happens, use the button below.",
  playOpeningCta: "Open the game",
  playUnpublishedTitle: "Pugo isn't published yet",
  playUnpublishedBody:
    "This deployment does not carry the game yet. Build it with pnpm game:export:web and stage it with pnpm game:stage:web.",
  howToPlayLead:
    "There is nothing to study. Pick a little machine, change one piece, and watch what happens.",
  stepStart: "Start",
  stepStartHow:
    "Choose a ready-made machine, like a little journey, a morning clock, a clicker or a bloom, or begin with an empty box.",
  stepPlace: "Place",
  stepPlaceHow:
    "Tap a piece, then tap where it should go. Dragging works too, and so does the keyboard.",
  stepConnect: "Connect",
  stepConnectHow:
    "Bring two edges together. A ring and a name show the connection before anything changes.",
  stepWatch: "Watch",
  stepWatchHow:
    "Press Play. The egg rolls, the gears turn, and the clock ticks on the machine's own time.",
  stepUndo: "Undo",
  stepUndoHow:
    "Every change can be undone. A cracked egg is simply replaced; the rest of your machine keeps going.",
  howToPlayNote:
    "Works with touch, mouse and keyboard. No account is needed to start.",
  aboutLead: "A cozy desktop machine builder, starting in your browser.",
  aboutBody:
    "Pugo is a side-on grid box of recognizable, reusable pieces. Your machine is the companion; Pugo the quail is its signature character, not a pet that needs care. Make a toy, a small useful instrument like a clock or a clicker, or both.",
  aboutPlatform:
    "This first release is free and runs in desktop and mobile browsers. One Godot application powers the game; this site is its front door.",
  notFoundTitle: "Page not found",
  notFoundBody: "That page does not exist. Return home to continue.",
  errorTitle: "Something went wrong",
  errorBody: "An unexpected error occurred. Try again, or return home.",
  tryAgain: "Try again",
  backHome: "Back to home",
} as const;
