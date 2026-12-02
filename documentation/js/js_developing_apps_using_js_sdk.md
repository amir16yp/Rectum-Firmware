# Developing apps using JavaScript SDK {#js_developing_apps_using_js_sdk}

After [your first plain script](#js_your_first_js_app), use the Rectum JavaScript SDK for TypeScript, editor completion, one-command build/upload, and SDK version enforcement.

## Packages

| Package | Role |
|---------|------|
| [`@rectum/fz-sdk`](../applications/system/js_app/packages/fz-sdk) | Typings for globals + modules, `fz-sdk` CLI (`build` / `upload`), TypeDoc |
| [`@rectum/create-fz-app`](../applications/system/js_app/packages/create-fz-app) | Interactive scaffolder |

Scripts built with the official `@flipperdevices/fz-sdk` still run on Rectum when they stick to baseline APIs. Rectum-only modules need feature checks (`doesSdkSupport`) if you care about OFW portability.

## Scaffold

Requires Node.js 18+ and npm, pnpm, or yarn.

```sh
pnpm create @rectum/create-fz-app
# npm:  npx @rectum/create-fz-app
# yarn: yarn create @rectum/create-fz-app
```

Or from a firmware checkout (local path install):

```sh
pnpm --dir applications/system/js_app/packages/fz-sdk install
cd /path/to/my-app
pnpm add -D /absolute/path/to/Rectum-Firmware/applications/system/js_app/packages/fz-sdk
```

Then:

```sh
cd my-flip-app
pnpm start   # tsc → fz-sdk build → fz-sdk upload
```

Connect the Flipper over USB first. The CLI uploads to `/ext/apps/Scripts/…` and runs `js <path>`.

## Project layout

```
my-flip-app/
  index.ts              # app entry (TypeScript)
  fz-sdk.config.json5   # build + upload paths, minify, enforceSdkVersion
  tsconfig.json         # includes SDK global.d.ts
  package.json
```

### Imports

```ts
import * as eventLoop from "@rectum/fz-sdk/event_loop";
import * as gui from "@rectum/fz-sdk/gui";
import * as dialog from "@rectum/fz-sdk/gui/dialog";
```

On the device these become `require("@flipperdevices/fz-sdk/…")`, which the firmware strips down to the built-in module name.

**Order:** `event_loop` → `gui` → `gui/*`.

### Config (`fz-sdk.config.json5`)

- `build.output` — compiled script path
- `build.minify` — size vs debuggability (default `false`)
- `build.enforceSdkVersion` — prepend `checkSdkCompatibility(major, minor)` from the SDK package version
- `upload.input` / `upload.output` — host file → Flipper path

## SDK vs plain Flipper JS

| Topic | Plain `.js` | SDK TypeScript |
|-------|-------------|----------------|
| Modules | `require("gui")` | `import * as gui from "@rectum/fz-sdk/gui"` |
| Multi-file | `load()` | Prefer single entry; `load()` skips TS checking |
| Language | Hand-written mJS subset | Transpiled to mJS subset — still no real closures |
| Types | None | Full `.d.ts` completion |

Cast event payloads when needed: `let text = item as string`.

## Compatibility helpers

See [built-ins](#js_builtin_sdk_compatibility) and the [language guide](#js_language) for feature flags Rectum exposes (`subghz`, `i2c`, `blebeacon`, …).

## Next

[Using JavaScript modules](#js_using_js_modules) · [Language dialect](#js_language)
