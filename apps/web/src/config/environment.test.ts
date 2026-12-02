import { describe, expect, it } from "vitest";

import { resolveAppEnvironment } from "./environment";

/** `env("APP_ENV=preview")` → `{ APP_ENV: "preview" }`. */
function env(...pairs: string[]): Record<string, string> {
  return Object.fromEntries(
    pairs.map((pair): [string, string] => {
      const split = pair.indexOf("=");
      return [pair.slice(0, split), pair.slice(split + 1)];
    }),
  );
}

describe("resolveAppEnvironment (ENV-001)", () => {
  it("defaults to offline local development with stub services", () => {
    const local = { appEnv: "development", serviceMode: "stub" };
    expect(resolveAppEnvironment({})).toEqual(local);
    expect(resolveAppEnvironment(env("APP_ENV=", "SERVICE_MODE="))).toEqual(
      local,
    );
  });

  it("normalizes Vercel's target environment, including a custom staging target", () => {
    expect(resolveAppEnvironment(env("VERCEL_TARGET_ENV=preview"))).toEqual({
      appEnv: "preview",
      serviceMode: "integrated",
    });
    expect(resolveAppEnvironment(env("VERCEL_TARGET_ENV=staging"))).toEqual({
      appEnv: "staging",
      serviceMode: "integrated",
    });
    expect(
      resolveAppEnvironment(
        env("APP_ENV=production", "VERCEL_TARGET_ENV=preview"),
      ).appEnv,
    ).toBe("production");
  });

  it("allows integrated services locally", () => {
    expect(
      resolveAppEnvironment(env("SERVICE_MODE=integrated")).serviceMode,
    ).toBe("integrated");
  });

  it("refuses stub services in every hosted environment", () => {
    for (const appEnv of ["preview", "staging", "production"]) {
      expect(() =>
        resolveAppEnvironment(env(`APP_ENV=${appEnv}`, "SERVICE_MODE=stub")),
      ).toThrow(`SERVICE_MODE=stub is refused in APP_ENV=${appEnv}`);
    }
  });

  it("fails clearly on unknown values", () => {
    expect(() => resolveAppEnvironment(env("APP_ENV=qa"))).toThrow(
      'APP_ENV must be one of development, preview, staging, production; got "qa"',
    );
    expect(() => resolveAppEnvironment(env("SERVICE_MODE=mock"))).toThrow(
      'SERVICE_MODE must be one of stub, integrated; got "mock"',
    );
    expect(() =>
      resolveAppEnvironment(env("VERCEL_TARGET_ENV=my-branch-env")),
    ).toThrow('got "my-branch-env"');
  });
});
