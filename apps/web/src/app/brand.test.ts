import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { describe, expect, it } from "vitest";
import { SiteMascot } from "@/content/site";

/**
 * The site's mascot is the shipped game sprite, not a second drawing of it:
 * the Pugo PNG is one of only three authored illustrations the product
 * allows. The web copy must stay byte-identical to the game's, and its
 * declared size must be the PNG's real size.
 */

const webCopy = readFileSync(resolve(process.cwd(), `public${SiteMascot.src}`));
const gameSprite = readFileSync(
  resolve(process.cwd(), "../../game/assets/sprites/pugo/pugo.png"),
);

describe("brand mascot", () => {
  it("serves the exact game sprite", () => {
    expect(webCopy.equals(gameSprite)).toBe(true);
  });

  it("declares the PNG's real dimensions", () => {
    expect(webCopy.subarray(1, 4).toString("ascii")).toBe("PNG");
    expect(webCopy.readUInt32BE(16)).toBe(SiteMascot.width);
    expect(webCopy.readUInt32BE(20)).toBe(SiteMascot.height);
  });
});
