# Rectum Firmware JavaScript API

Type declarations and reference docs for the native JS modules shipped with
**Rectum Firmware** for Flipper Zero.

This package (`@rectum/fz-sdk`) is the supported SDK for writing TypeScript
apps that transpile down to the on-device mJS dialect. Plain `.js` scripts can
also call the same modules via `require("module_name")`.

## Start here

1. **Language dialect** — mJS is not browser JavaScript. Read the language guide
   in the firmware tree: `documentation/js/js_language.md` (no classes, no
   arrows, no async/await, no closures over outer locals, limited stdlib).
2. **Scaffold an app** — `pnpm create @rectum/create-fz-app` or
   `npx @rectum/create-fz-app`.
3. **This TypeDoc site** — browse modules (`gui`, `event_loop`, `storage`, …)
   and the global builtins in `global`.

## SDK version

| Field | Value |
|-------|-------|
| JS SDK | **1.0** |
| `flipper.firmwareVendor` | `"rectum"` |
| Compatible OFW require prefix | `@flipperdevices/fz-sdk/…` |

Use `checkSdkCompatibility` / `doesSdkSupport` rather than string-matching the
vendor name when deciding whether an API exists.

## Extra features on Rectum

`blebeacon`, `i2c`, `spi`, `infrared-send`, `subghz`, `usbdisk`, `vgm`,
`gui-textinput-illegalsymbols`, `storage-virtual`, `usbdisk-createimage`.

## Module map

| Module | Purpose |
|--------|---------|
| *(globals)* | `print`, `delay`, `require`, `load`, SDK gates, `ArrayBuffer`, … |
| `event_loop` | Timers, subscriptions, queues — required before GUI/GPIO |
| `gui` / `gui/*` | ViewDispatcher and stock views |
| `gpio` | Digital / analog / interrupt / PWM pins |
| `storage` | Files, dirs, FatFs virtual mounts |
| `serial` | USART / LPUART |
| `badusb` | USB HID keyboard |
| `notification` | LED / vibro / success-error cues |
| `math` | Math helpers |
| `flipper` | Device name, battery, SDK version |
| `flipperhttp` | WiFi Dev Board / FlipperHTTP (pure JS, bundled) |
| `i2c` / `spi` | Bus I/O (feature-gated) |
| `infrared` | IR blast (feature-gated) |
| `subghz` | Sub-GHz TX helpers (feature-gated) |
| `blebeacon` | BLE advertiser (feature-gated) |
| `usbdisk` | USB mass storage emulation (feature-gated) |
| `vgm` | Video Game Module orientation (feature-gated) |

Human-oriented guides also live under `documentation/js/` in the firmware repo.
API details on this site are generated from the `.d.ts` sources — prefer them
when a hand-written page disagrees.
