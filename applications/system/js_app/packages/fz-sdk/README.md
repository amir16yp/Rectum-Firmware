# `@rectum/fz-sdk`

TypeScript typings, documentation, and CLI for **Rectum Firmware** JavaScript
apps on Flipper Zero.

Fork lineage: official [`@flipperdevices/fz-sdk`](https://www.npmjs.com/package/@flipperdevices/fz-sdk)
→ Momentum extras → Rectum (`firmwareVendor: "rectum"`, JS SDK **1.0**).

## Install

```sh
pnpm add -D @rectum/fz-sdk
# npm i -D @rectum/fz-sdk
```

From a firmware tree checkout:

```sh
pnpm add -D /path/to/Rectum-Firmware/applications/system/js_app/packages/fz-sdk
```

Scaffold a project:

```sh
pnpm create @rectum/create-fz-app
```

## CLI

```sh
pnpm exec fz-sdk build    # reads ./fz-sdk.config.json5
pnpm exec fz-sdk upload
```

`build` transpiles with an mJS-safe esbuild feature set, rewrites
`@rectum/fz-sdk/…` (and legacy `@next-flip/fz-sdk-mntm/…`) requires to
`@flipperdevices/fz-sdk/…` for the device, and can inject
`checkSdkCompatibility`.

## Documentation

| Resource | Location |
|----------|----------|
| Language dialect (must-read) | `documentation/js/js_language.md` in the firmware repo |
| Module guides | `documentation/js/` |
| Generated API reference | `pnpm docs` → `./docs` (TypeDoc) |
| Examples | `applications/system/js_app/examples/apps/Scripts` |

## FlipperHTTP / WiFi Dev Board

```ts
import * as fhttp from "@rectum/fz-sdk/flipperhttp";
fhttp.init();
fhttp.ping();
```

Pure-JS UART client for [FlipperHTTP](https://github.com/jblanked/FlipperHTTP)
firmware on the WiFi Developer Board. Bundled into your app (not a `.fal`).

## Compatibility

Use `doesSdkSupport` / `checkSdkFeatures` for Rectum extras (`subghz`, `i2c`,
`spi`, `infrared-send`, `blebeacon`, `usbdisk`, `vgm`, `storage-virtual`, …).
Baseline OFW scripts keep working; Rectum-only APIs should be gated if you
target multiple firmwares.

## License

GPL-3.0-only
