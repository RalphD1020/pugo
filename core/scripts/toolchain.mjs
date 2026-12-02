/**
 * Resolve the pinned C++ toolchain without a developer shell:
 *   - MSVC STL, Windows SDK and linker environment via vswhere + vcvars64
 *     (Windows only; vswhere's location is fixed by Microsoft)
 *   - clang++ / llvm-profdata / llvm-cov / clang-format from one LLVM
 *     install (`LLVM_ROOT`, else PATH) so the profile format always matches
 *   - CMake and Ninja from PATH
 *   - Emscripten from the emsdk at `EMSDK`
 * Versions fail closed against the ADR pins. Machine paths are never
 * hardcoded.
 *
 * @see ../../docs/architecture/decisions/0001-toolchain.md
 * @see ../../docs/reference/core.md
 */

import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { delimiter, dirname, join } from "node:path";
import { envValue, withPersistedEnv } from "../../scripts/persisted-env.mjs";
import { PINS } from "../../scripts/toolchain-pins.mjs";

export const EXPECTED_CLANG_MAJOR = Number(PINS.llvm.version.split(".")[0]);
export const EXPECTED_EMSCRIPTEN = PINS.emscripten.version;
export const EXPECTED_VISUAL_STUDIO_MAJOR = PINS.msvc.visualStudioMajor;
export const EXPECTED_MSVC_TOOLSET = PINS.msvc.toolset;
export const EXPECTED_WINDOWS_SDK = PINS.msvc.windowsSdk;
const EXE = process.platform === "win32" ? ".exe" : "";
// A terminal opened before a tool was installed still resolves it.
const ENV = withPersistedEnv();

function pathKey(env) {
  return Object.keys(env).find((key) => key.toLowerCase() === "path") ?? "PATH";
}

export function which(name, env = ENV) {
  const tool = process.platform === "win32" ? "where" : "which";
  const result = spawnSync(tool, [name], { encoding: "utf8", env });
  if (result.status !== 0) return null;
  return (
    (result.stdout ?? "").split(/\r?\n/).find((line) => line.trim()) ?? null
  );
}

function msvcEnvironment() {
  if (process.platform !== "win32") return { ...ENV };
  const vswhere = join(
    envValue(ENV, "ProgramFiles(x86)") ?? "",
    "Microsoft Visual Studio",
    "Installer",
    "vswhere.exe",
  );
  if (!existsSync(vswhere)) {
    throw new Error(
      'Visual Studio Build Tools not found. Install: winget install --id Microsoft.VisualStudio.BuildTools -e --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"',
    );
  }
  const installation = spawnSync(
    vswhere,
    [
      "-latest",
      "-products",
      "*",
      "-requires",
      "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
      "-property",
      "installationPath",
    ],
    { encoding: "utf8" },
  ).stdout.trim();
  const vcvars = join(installation, "VC", "Auxiliary", "Build", "vcvars64.bat");
  if (!installation || !existsSync(vcvars)) {
    throw new Error(
      "MSVC x64 build tools (VCTools workload) are not installed.",
    );
  }
  const result = spawnSync(
    "cmd.exe",
    [
      "/d",
      "/s",
      "/c",
      `"call "${vcvars}" ${EXPECTED_WINDOWS_SDK} -vcvars_ver=${EXPECTED_MSVC_TOOLSET} >nul && set"`,
    ],
    {
      encoding: "utf8",
      env: ENV,
      windowsVerbatimArguments: true,
    },
  );
  if (result.status !== 0)
    throw new Error(`vcvars64.bat failed: ${result.stderr}`);
  const env = {};
  for (const line of result.stdout.split(/\r?\n/)) {
    const index = line.indexOf("=");
    if (index > 0) env[line.slice(0, index)] = line.slice(index + 1);
  }
  return env;
}

/**
 * The effective MSVC identity from a vcvars64 environment: Visual Studio,
 * MSVC toolset (compiler and linker), Windows SDK, target arch and the runner
 * image (`local` off GitHub). Fails closed unless it is the ADR 0001 pin, so a
 * drifted image or machine cannot build silently.
 */
export function msvcIdentity(env) {
  const tools = envValue(env, "VCToolsVersion");
  const sdk = envValue(env, "WindowsSDKVersion")?.replace(/\\$/, "");
  const arch = envValue(env, "VSCMD_ARG_TGT_ARCH");
  const visualStudio =
    envValue(env, "VSCMD_VER") ?? envValue(env, "VisualStudioVersion");
  if (!tools || !sdk) {
    throw new Error(
      `vcvars64 provided no VCToolsVersion or WindowsSDKVersion; install MSVC ${EXPECTED_MSVC_TOOLSET} and Windows SDK ${EXPECTED_WINDOWS_SDK}`,
    );
  }
  const pinned =
    String(visualStudio).split(".")[0] === EXPECTED_VISUAL_STUDIO_MAJOR &&
    tools.startsWith(`${EXPECTED_MSVC_TOOLSET}.`) &&
    sdk === EXPECTED_WINDOWS_SDK &&
    arch === "x64";
  if (!pinned) {
    throw new Error(
      `MSVC environment is Visual Studio ${visualStudio}, MSVC ${tools}, SDK ${sdk}, ${arch}; ADR 0001 pins Visual Studio ${EXPECTED_VISUAL_STUDIO_MAJOR}.x, MSVC ${EXPECTED_MSVC_TOOLSET}, SDK ${EXPECTED_WINDOWS_SDK}, x64`,
    );
  }
  const imageOs = envValue(env, "ImageOS");
  const image = imageOs
    ? `${imageOs} ${envValue(env, "ImageVersion")}`
    : "local";
  return `Visual Studio ${visualStudio}, MSVC ${tools}, Windows SDK ${sdk}, ${arch}, image ${image}`;
}

function llvmTool(llvmBin, name) {
  return join(llvmBin, `${name}${EXE}`);
}

/** The LLVM bin directory without the MSVC environment (for clang-format). */
export function resolveLlvmBin(env = ENV) {
  const root = envValue(env, "LLVM_ROOT");
  if (root) return join(root, "bin");
  const clang = which("clang++", env);
  if (!clang) {
    throw new Error(
      "clang++ not found. Install LLVM (winget install --id LLVM.LLVM -e) and add its bin to PATH, or set LLVM_ROOT.",
    );
  }
  return dirname(clang);
}

export function clangFormat() {
  const tool = llvmTool(resolveLlvmBin(), "clang-format");
  if (!existsSync(tool)) throw new Error(`clang-format not found at ${tool}`);
  return tool;
}

export function resolveNativeToolchain() {
  const env = msvcEnvironment();
  const llvmBin = resolveLlvmBin({ ...ENV, ...env });
  const key = pathKey(env);
  env[key] = `${llvmBin}${delimiter}${env[key] ?? ""}`;
  const clang = llvmTool(llvmBin, "clang++");
  const version =
    spawnSync(clang, ["--version"], { encoding: "utf8", env }).stdout ?? "";
  const major = Number(/clang version (\d+)\./.exec(version)?.[1]);
  if (major !== EXPECTED_CLANG_MAJOR) {
    throw new Error(
      `clang version mismatch: expected ${EXPECTED_CLANG_MAJOR}.x, got ${version.split(/\r?\n/)[0] || "(none)"}`,
    );
  }
  for (const tool of ["cmake", "ninja"]) {
    if (!which(tool, env))
      throw new Error(
        `${tool} not found on PATH (winget: Kitware.CMake / Ninja-build.Ninja)`,
      );
  }
  return {
    env,
    clang: version.split(/\r?\n/)[0],
    msvc:
      process.platform === "win32"
        ? msvcIdentity(env)
        : `not applicable (${process.platform})`,
    profdata: llvmTool(llvmBin, "llvm-profdata"),
    cov: llvmTool(llvmBin, "llvm-cov"),
    tidy: llvmTool(llvmBin, "clang-tidy"),
  };
}

export function resolveWasmToolchain(native) {
  const emsdk = envValue(ENV, "EMSDK");
  const toolchainFile = emsdk
    ? join(
        emsdk,
        "upstream",
        "emscripten",
        "cmake",
        "Modules",
        "Platform",
        "Emscripten.cmake",
      )
    : "";
  if (!emsdk || !existsSync(toolchainFile)) {
    throw new Error(
      `Emscripten not found. Install emsdk, run \`emsdk install ${EXPECTED_EMSCRIPTEN}\` and \`emsdk activate ${EXPECTED_EMSCRIPTEN}\`, and set EMSDK to its folder.`,
    );
  }
  const env = {
    ...native.env,
    EMSDK: emsdk,
    EM_CONFIG: join(emsdk, ".emscripten"),
  };
  const emcc = join(
    emsdk,
    "upstream",
    "emscripten",
    process.platform === "win32" ? "emcc.bat" : "emcc",
  );
  const version =
    spawnSync(emcc, ["--version"], {
      encoding: "utf8",
      env,
      shell: process.platform === "win32",
    }).stdout ?? "";
  const actual = /emcc \(Emscripten[^)]*\) (\d+\.\d+\.\d+)/.exec(version)?.[1];
  if (actual !== EXPECTED_EMSCRIPTEN) {
    throw new Error(
      `Emscripten version mismatch: expected ${EXPECTED_EMSCRIPTEN}, got ${actual ?? "(none)"}`,
    );
  }
  return { env, emscripten: actual };
}
