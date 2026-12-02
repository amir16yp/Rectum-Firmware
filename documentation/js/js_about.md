# About the JavaScript engine {#js_about_js_engine}

Rectum Firmware embeds a JavaScript runtime so you can ship Flipper apps as scripts on the SD card — no C toolchain required for many tasks.

The engine is a patched [mJS](https://github.com/cesanta/mjs) build (microcontroller-oriented: small flash/RAM footprint) with Flipper-specific extensions such as compact binary arrays (`ArrayBuffer` / typed arrays) and a large set of native modules (GUI, GPIO, storage, Sub-GHz, infrared, …).

> [!important]
> This is **not** browser JavaScript. Unsupported syntax (arrows, classes, async/await, real closures, most of the ES standard library) will fail on-device. Read the [language dialect guide](#js_language) before writing non-trivial scripts.

Scripts live under `/ext/apps/Scripts/` and run from **Apps → Scripts** or via CLI (`js /ext/apps/Scripts/foo.js`). For iterative development, use the [`@rectum/fz-sdk`](../applications/system/js_app/packages/fz-sdk) TypeScript toolchain.

On Rectum, `require("flipper").firmwareVendor` is `"rectum"` and the JS SDK version is **1.0**. Prefer `doesSdkSupport([...])` over vendor-string checks when gating APIs.

**Next step:** [Language (mJS dialect)](#js_language) → [Your first JavaScript app](#js_your_first_js_app)
