import eslint from "@eslint/js";
import tseslint from "typescript-eslint";
import nextPlugin from "@next/eslint-plugin-next";
import reactHooks from "eslint-plugin-react-hooks";

// Google TypeScript Style Guide, semantic rules only: Prettier owns layout.
// React components are PascalCase functions (React's contract), and Next.js
// route-convention files must default-export (Next's contract); everything
// else follows Google's named-export rule.
const NEXT_ROUTE_FILES = [
  "src/app/**/page.tsx",
  "src/app/**/layout.tsx",
  "src/app/**/error.tsx",
  "src/app/**/global-error.tsx",
  "src/app/**/not-found.tsx",
];

export default tseslint.config(
  eslint.configs.recommended,
  ...tseslint.configs.recommendedTypeChecked,
  {
    ignores: [
      ".next/**",
      "out/**",
      "node_modules/**",
      "coverage/**",
      "next-env.d.ts",
      // Engine output staged for /play: Godot owns it, we only serve it.
      "public/game/**",
      "scripts/**",
    ],
  },
  {
    languageOptions: {
      parserOptions: {
        projectService: { allowDefaultProject: ["*.mjs"] },
        tsconfigRootDir: import.meta.dirname,
      },
    },
    plugins: {
      "@next/next": nextPlugin,
      "react-hooks": reactHooks,
    },
    rules: {
      ...nextPlugin.configs.recommended.rules,
      ...nextPlugin.configs["core-web-vitals"].rules,
      "react-hooks/rules-of-hooks": "error",
      "react-hooks/exhaustive-deps": "error",
      "@typescript-eslint/no-explicit-any": "error",
      "@typescript-eslint/no-unused-vars": "error",
      curly: ["error", "all"],
      eqeqeq: ["error", "always"],
      "guard-for-in": "error",
      "no-new-wrappers": "error",
      "one-var": ["error", "never"],
      "prefer-arrow-callback": "error",
      radix: "error",
      "no-restricted-properties": [
        "error",
        { object: "describe", property: "only" },
        { object: "it", property: "only" },
        { object: "test", property: "only" },
      ],
      "@typescript-eslint/array-type": ["error", { default: "array-simple" }],
      "@typescript-eslint/consistent-type-assertions": [
        "error",
        { assertionStyle: "as", objectLiteralTypeAssertions: "never" },
      ],
      "@typescript-eslint/consistent-type-definitions": ["error", "interface"],
      "@typescript-eslint/explicit-member-accessibility": [
        "error",
        { accessibility: "no-public" },
      ],
      "@typescript-eslint/only-throw-error": "error",
      "@typescript-eslint/switch-exhaustiveness-check": "error",
      "@typescript-eslint/naming-convention": [
        "error",
        { selector: "default", format: ["camelCase"] },
        { selector: "import", format: ["camelCase", "PascalCase"] },
        { selector: "function", format: ["camelCase", "PascalCase"] },
        {
          selector: "variable",
          format: ["camelCase", "PascalCase", "UPPER_CASE"],
        },
        { selector: "typeLike", format: ["PascalCase"] },
        { selector: "enumMember", format: ["UPPER_CASE"] },
        // Environment keys are the environment's names, inlined by Next.js.
        {
          selector: ["objectLiteralProperty", "typeProperty"],
          filter: { regex: "^NEXT_PUBLIC_", match: true },
          format: ["UPPER_CASE"],
        },
        {
          selector: ["objectLiteralProperty", "typeProperty"],
          modifiers: ["requiresQuotes"],
          format: null,
        },
      ],
    },
  },
  {
    files: ["src/**/*.{ts,tsx}"],
    ignores: NEXT_ROUTE_FILES,
    rules: {
      "no-restricted-syntax": [
        "error",
        {
          selector: "ExportDefaultDeclaration",
          message: "Use named exports (Google TypeScript Style Guide).",
        },
      ],
    },
  },
);
