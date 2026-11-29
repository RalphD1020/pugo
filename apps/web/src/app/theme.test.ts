import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { describe, expect, it } from "vitest";
import { SiteMascot, SiteTheme } from "@/content/site";

/**
 * WCAG 2.2 contrast gate for the `@theme` tokens in globals.css: text pairs
 * ≥ 4.5:1 (1.4.3) and essential non-text boundaries ≥ 3:1 (1.4.11). The
 * formula lives here, independent of the stylesheet it checks.
 */

// Vitest runs from the package root; jsdom's import.meta.url is not a file URL.
const css = readFileSync(resolve(process.cwd(), "src/app/globals.css"), "utf8");

function token(name: string): string {
  const value = new RegExp(`--color-${name}:\\s*(#[0-9a-f]{6})`, "i").exec(
    css,
  )?.[1];
  if (value === undefined) throw new Error(`missing --color-${name}`);
  return value.toLowerCase();
}

function channel(hex: string, start: number): number {
  const value = Number.parseInt(hex.slice(start, start + 2), 16) / 255;
  return value <= 0.04045 ? value / 12.92 : ((value + 0.055) / 1.055) ** 2.4;
}

function luminance(hex: string): number {
  return (
    0.2126 * channel(hex, 1) +
    0.7152 * channel(hex, 3) +
    0.0722 * channel(hex, 5)
  );
}

function contrast(a: string, b: string): number {
  const first = luminance(a);
  const second = luminance(b);
  return (Math.max(first, second) + 0.05) / (Math.min(first, second) + 0.05);
}

const TEXT_PAIRS: ReadonlyArray<readonly [string, string]> = [
  ["ink", "canvas"],
  ["ink", "paper"],
  ["ink-muted", "canvas"],
  ["ink-muted", "paper"],
  ["ink", "mechanism"],
  ["ink", "mechanism-hover"],
  ["protection", "canvas"],
  ["protection", "paper"],
];

const BOUNDARY_PAIRS: ReadonlyArray<readonly [string, string]> = [
  ["focus", "canvas"],
  ["focus", "paper"],
  ["focus", "mechanism"],
  ["ink", "canvas"],
  ["ink", "paper"],
  ["protection", "paper"],
];

describe("theme contrast", () => {
  it("knows the formula's fixed points", () => {
    expect(contrast("#000000", "#ffffff")).toBeCloseTo(21, 5);
    expect(contrast("#777777", "#777777")).toBeCloseTo(1, 5);
  });

  it("keeps the UX palette's named colors", () => {
    expect(token("canvas")).toBe("#f6f1e4");
    expect(token("mechanism")).toBe("#ce9949");
    expect(token("protection")).toBe("#39777d");
    expect(token("ink")).toBe("#343a37");
  });

  it.each(TEXT_PAIRS)(
    "%s text on %s reaches 4.5:1",
    (foreground, background) => {
      expect(
        contrast(token(foreground), token(background)),
      ).toBeGreaterThanOrEqual(4.5);
    },
  );

  it.each(BOUNDARY_PAIRS)(
    "%s boundary on %s reaches 3:1",
    (foreground, background) => {
      expect(
        contrast(token(foreground), token(background)),
      ).toBeGreaterThanOrEqual(3);
    },
  );

  it("keeps metadata colors in step with the stylesheet", () => {
    expect(SiteTheme.background).toBe(token("canvas"));
    expect(SiteTheme.themeColor).toBe(token("canvas"));
  });

  /**
   * `theme_color` paints the browser chrome on a phone and
   * `background_color` is the whole screen while an installed app starts.
   * The manifest is a hand-authored file no bundler checks.
   */
  it("keeps the installable app's colors and icon in step too", () => {
    const manifest = JSON.parse(
      readFileSync(resolve(process.cwd(), "public/site.webmanifest"), "utf8"),
    ) as {
      background_color: string;
      theme_color: string;
      icons: ReadonlyArray<{ src: string; sizes: string }>;
    };
    expect(manifest.background_color).toBe(SiteTheme.background);
    expect(manifest.theme_color).toBe(SiteTheme.themeColor);
    expect(manifest.icons).toContainEqual(
      expect.objectContaining({
        src: SiteMascot.src,
        sizes: `${SiteMascot.width}x${SiteMascot.height}`,
      }),
    );
  });

  /** One palette, two languages: the game's `PugoPalette` names the same colors. */
  it("keeps the game palette in step with the stylesheet", () => {
    const palette = readFileSync(
      resolve(
        process.cwd(),
        "../../game/src/presentation/theme/pugo_palette.gd",
      ),
      "utf8",
    );
    const pairs: ReadonlyArray<readonly [string, string]> = [
      ["CANVAS", "canvas"],
      ["PAPER", "paper"],
      ["CUT", "cut"],
      ["INK", "ink"],
      ["INK_MUTED", "ink-muted"],
      ["MECHANISM", "mechanism"],
      ["PROTECTION", "protection"],
    ];
    for (const [constant, name] of pairs) {
      const value = new RegExp(
        `const ${constant} := Color\\("(#[0-9a-f]{6})"\\)`,
        "i",
      ).exec(palette)?.[1];
      expect(value?.toLowerCase(), constant).toBe(token(name));
    }
  });

  it("fails loudly on a missing token", () => {
    expect(() => token("does-not-exist")).toThrow(
      "missing --color-does-not-exist",
    );
  });
});
