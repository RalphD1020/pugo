/**
 * Deployment environment and service mode (ENV-001). The one module that
 * reads `APP_ENV`, `SERVICE_MODE` and Vercel's target environment; everything
 * else receives the resolved value. `NODE_ENV` keeps its Next.js meaning and
 * is not read here.
 *
 * Hosted environments refuse stub services, so a development-only identity,
 * entitlement or payment stub can never be deployed. `next.config.ts` resolves
 * this at build and startup, which turns a misconfigured deployment into a
 * failed build instead of a running site.
 *
 * Implements: spec/invariants.md#env-001
 *
 * @see ../../next.config.ts
 * @see ../../../../docs/concepts/web.md
 */

export const APP_ENVS = [
  "development",
  "preview",
  "staging",
  "production",
] as const;
export type AppEnv = (typeof APP_ENVS)[number];

export const SERVICE_MODES = ["stub", "integrated"] as const;
export type ServiceMode = (typeof SERVICE_MODES)[number];

export interface AppEnvironment {
  readonly appEnv: AppEnv;
  readonly serviceMode: ServiceMode;
}

type Env = Readonly<Record<string, string | undefined>>;

function oneOf<T extends string>(
  name: string,
  value: string,
  allowed: readonly T[],
): T {
  if ((allowed as readonly string[]).includes(value)) {
    return value as T;
  }
  throw new Error(
    `${name} must be one of ${allowed.join(", ")}; got "${value}"`,
  );
}

/**
 * `APP_ENV` wins; otherwise Vercel's `VERCEL_TARGET_ENV` (production, preview,
 * development or a custom environment name such as `staging`); otherwise
 * local development. The service mode defaults to `stub` only in development.
 */
export function resolveAppEnvironment(env: Env): AppEnvironment {
  const appEnv = oneOf(
    "APP_ENV",
    env.APP_ENV || env.VERCEL_TARGET_ENV || "development",
    APP_ENVS,
  );
  const serviceMode = oneOf(
    "SERVICE_MODE",
    env.SERVICE_MODE || (appEnv === "development" ? "stub" : "integrated"),
    SERVICE_MODES,
  );
  if (serviceMode === "stub" && appEnv !== "development") {
    throw new Error(
      `SERVICE_MODE=stub is refused in APP_ENV=${appEnv}: hosted environments use integrated services`,
    );
  }
  return { appEnv, serviceMode };
}
