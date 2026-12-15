# Vercel deployment — 404 NOT_FOUND fix (Bangla)

## What caused the 404?

This repository is **not a Vercel-native Node/React application**. Its original UI is served locally by `./webui` (a long-running HTTP server written in C), while frontend assets live under `web/` rather than at the Git repository root. Vercel cannot run a persistent C web server as an ordinary static deployment.

## Deployment-ready solution

The repository includes:

- `vercel.json` — Vercel framework and build configuration.
- `package.json` + `scripts/vercel-build.mjs` — compiles the **existing C11 compiler** using the platform GCC and copies `web/*` to `public/*`.
- `api/compile.js` — Node.js serverless adapter which invokes the **real C `cminorcc` binary** in a temporary directory. The compiler itself is **still C**, not rewritten in JavaScript.
- `api/health.js` — reports whether the compiler was successfully bundled and is executable.
- `api/example.js` — loads the four C Minor example programs.

## Vercel project settings (important)

In the Vercel project dashboard, go to **Settings → Build and Deployment** and verify:

1. **Root Directory:** repository root (`./`), **NOT** `web`, `src`, or `public`.
2. **Framework Preset:** Other (or no framework).
3. **Build Command:** `npm run build` (the repo's `vercel.json` supplies this).
4. **Output Directory:** `public` (the repo's `vercel.json` supplies this).
5. **Production Branch:** `main`.
6. **Node.js:** a supported 20+ runtime (22.x is a good choice).

Deploy/redeploy the latest `main` commit and check Build Logs. You should see **Built public UI + bin/cminorcc**. If the build logs say `gcc: command not found`, the build environment is missing GCC and must be corrected.

## Verify the hosted result

- `https://YOUR-PROJECT.vercel.app/` — UI.
- `https://YOUR-PROJECT.vercel.app/styles.css` — frontend CSS (should not 404).
- `https://YOUR-PROJECT.vercel.app/api/health` — JSON with `"compiler_available":true`.
- Select **Validate code** then **Run validation** inside the website. It should return `Source checks passed`.
- `Tokens`, `AST`, `Symbols`, `Student IR` and `LLVM IR` use the **real C compiler**, without the local HTTP server.

**Assembly (`.s`)** is unavailable in the Vercel serverless demo, because LLVM `llc` is not bundled. For SRS native x86-64 backend verification, run `make ui && ./webui` under Linux / Docker with LLVM installed.

## User privacy / deployment scope

When the UI is hosted on Vercel, submitted C Minor source is sent to a serverless function and stored temporarily in its `/tmp` directory for analysis. Files are deleted at the end of each invocation; this is different from local-only execution. Do not submit secrets or private code to a public demo.

## Run adapter tests locally

```bash
npm run build
npm run test:vercel
```

On Mac, the build script uses Clang instead of GCC by default. On Vercel's Linux build image, it uses GCC.

## If you still see 404

- Ensure the **same Vercel project** is connected to `abs-29/C-Minor-Compiler-C` (not another repository).
- Ensure the selected branch is **main**.
- Verify **Root Directory** is the repository root, not `web`.
- Redeploy the latest commit after Vercel finishes pulling GitHub changes.
- In the deployment's **Output** tab, verify `index.html`, `styles.css`, `app.js`, and `/api/*` routes exist.
- If `/` loads but compilation fails, inspect the **Function Logs** and `/api/health`; missing `bin/cminorcc` is a build/package issue.
