# JavaScript on Rectum Firmware {#js}

Rectum ships an mJS-based scripting runtime plus native modules for GUI, GPIO, storage, radios, and more.

## Canonical sources

| Source | Role |
|--------|------|
| [`js_language.md`](js_language.md) | **Language dialect** — what mJS accepts, closures, SDK transpile rules |
| [`packages/fz-sdk/**/*.d.ts`](../applications/system/js_app/packages/fz-sdk) | **API contract** — always authoritative for methods/props |
| [`examples/.../Scripts`](../applications/system/js_app/examples/apps/Scripts) | Runnable samples |
| Pages in this folder | Narrative guides (kept in sync by hand; prefer `.d.ts` on conflict) |
| TypeDoc from `@rectum/fz-sdk` (`pnpm docs` in the package) | Generated HTML API reference |

> Hand-written Flipper developer-doc pages were originally mirrored from upstream OFW docs. Rectum-specific modules and the language guide above supersede OFW pages where they differ.

## Guides

### Getting started

1. [About the JavaScript engine](js_about.md)
2. [Language (mJS dialect)](js_language.md)
3. [Data types](js_data_types.md)
4. [Your first JavaScript app](js_your_first_js_app.md)
5. [Developing apps using the JavaScript SDK](js_developing_apps_using_js_sdk.md)
6. [Using JavaScript modules](js_using_js_modules.md)
7. [Built-in methods](js_builtin.md)

### Modules

| Module | Doc |
|--------|-----|
| event_loop | [js_event_loop.md](js_event_loop.md) |
| gui (+ views) | [js_gui.md](js_gui.md) and `js_gui__*.md` |
| gpio | [js_gpio.md](js_gpio.md) |
| storage | [js_storage.md](js_storage.md) |
| serial | [js_serial.md](js_serial.md) |
| badusb | [js_badusb.md](js_badusb.md) |
| notification | [js_notification.md](js_notification.md) |
| math | [js_math.md](js_math.md) |
| flipper | [js_flipper.md](js_flipper.md) |
| flipperhttp | [js_flipperhttp.md](js_flipperhttp.md) |
| i2c | [js_i2c.md](js_i2c.md) |
| spi | [js_spi.md](js_spi.md) |
| subghz | [js_subghz.md](js_subghz.md) |
| infrared | [js_infrared.md](js_infrared.md) |
| blebeacon | [js_blebeacon.md](js_blebeacon.md) |
| usbdisk | [js_usbdisk.md](js_usbdisk.md) |
| vgm | [js_vgm.md](js_vgm.md) |

### SDK packages

- `@rectum/fz-sdk` — typings + `fz-sdk` CLI (`build` / `upload`)
- `@rectum/create-fz-app` — project scaffolder

```sh
pnpm create @rectum/create-fz-app
# or: npx @rectum/create-fz-app
```
