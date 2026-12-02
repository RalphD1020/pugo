/**
 * The parsed root `toolchain.json`: the one place versions and download
 * digests are pinned (ENG-TOOLCHAIN-001).
 *
 * @see ../toolchain.json
 */
import { readFileSync } from "node:fs";
import { join } from "node:path";

export const PINS = Object.freeze(
  JSON.parse(
    readFileSync(join(import.meta.dirname, "..", "toolchain.json"), "utf8"),
  ),
);
