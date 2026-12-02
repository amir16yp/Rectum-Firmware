# JavaScript language (mJS dialect) {#js_language}

Rectum Firmware runs scripts on a patched [mJS](https://github.com/cesanta/mjs) engine, not V8/SpiderMonkey/JavaScriptCore. Syntax and the standard library are a **deliberate subset** of modern JavaScript. Code that type-checks or builds with the SDK can still fail on-device if it uses unsupported language features.

This page is the language contract for Rectum JS. API surfaces live in the module docs and in the TypeScript declarations under `applications/system/js_app/packages/fz-sdk`.

## Two ways to write scripts

| Style | Where it runs | How you import modules |
|-------|---------------|------------------------|
| Plain `.js` on SD card | Directly in the interpreter (`Apps → Scripts` or CLI `js /ext/...`) | `let gui = require("gui");` |
| TypeScript via `@rectum/fz-sdk` | Built by esbuild, then uploaded as CommonJS-like `.js` | `import * as gui from "@rectum/fz-sdk/gui";` (rewritten to `@flipperdevices/fz-sdk/gui` for the device) |

The SDK build step **downlevels** TypeScript to the dialect mJS accepts (esbuild with modern syntax disabled). Prefer the SDK for anything non-trivial: you get types, a safer transpile target, and `checkSdkCompatibility` injection. Arrow functions in `.ts` sources are usually rewritten; do **not** rely on that for plain `.js` files you drop on the SD card.

## What works

### Values and types

- `undefined`, `null`, `boolean`, `number`, `string`
- `Object` (plain dictionaries with string keys)
- `Array` (homogeneous in practice; see caveats)
- `Function`
- `ArrayBuffer` and typed views: `Uint8Array`, `Int8Array`, `Uint16Array`, `Int16Array`, `Uint32Array`, `Int32Array`
- Opaque foreign pointers (`RawPointer`) returned by native modules — pass them back into native APIs only

Strings are **byte strings**, not UTF-16/Unicode code units. Multi-byte UTF-8 is not a first-class string model.

### Declarations and control flow

- `var`, `let`, `const`
- `function name() { ... }` and nested function declarations
- `if` / `else`, `for`, `while`, `do…while`, `switch`, `break`, `continue`, `return`
- `try` / `catch` / `throw` (error objects are limited compared to browsers)
- Ternary `? :`, short-circuit `&&` / `||`
- Equality `==` / `===`, relational operators, arithmetic, bitwise ops

### Objects and arrays

```js
let person = { name: "Yoel", age: 30 };
print(person.name);

let nums = [1, 2, 3];
nums.push(4);
print(nums.length);
let removed = nums.splice(1, 1); // take one element starting at index 1
```

Supported array methods on-device: `push`, `splice`, and the `length` field. Do not assume `map` / `filter` / `forEach` / `includes` exist unless you polyfill them yourself in plain JS (SDK apps should avoid needing them).

Supported string methods: `length`, `charCodeAt` / `at`, `indexOf`, `slice`, `toUpperCase`, `toLowerCase`.

Numbers have `toString(base?)`.

### Built-ins always present (no `require`)

See [Built-in methods](#js_builtin). Highlights:

- `print(...)`, `delay(ms)`, `require(name)`, `load(path, scope?)`, `die(message)`
- `parseInt(text, base?)`, `chr(n)`
- `console.log` / `debug` / `warn` / `error` (UART log levels)
- `__dirname`, `__filename`
- SDK gates: `sdkCompatibilityStatus`, `isSdkCompatible`, `checkSdkCompatibility`, `doesSdkSupport`, `checkSdkFeatures`

### Modules

Native modules are loaded once per script run:

```js
let math = require("math");
let notify = require("notification");
notify.success();
```

Prefix form also works after SDK transpile: `require("@flipperdevices/fz-sdk/math")` resolves to the same built-in `math` module.

Import order matters for several stacks:

1. `event_loop` before `gui` / `gpio`
2. `gui` before any `gui/*` view module

## What does **not** work

The SDK's esbuild target explicitly disables modern syntax. Treat the following as **unsupported on-device** even if TypeScript accepts them in your editor before transpile (and never hand-write them in plain `.js` scripts):

| Feature | Status | Use instead |
|---------|--------|-------------|
| Arrow functions `() => {}` | No | `function() {}` |
| `class` | No | Plain objects + functions |
| `async` / `await` / Promises | No | `event_loop` + callbacks |
| Generators / `for await` | No | — |
| `for…of` / `for…in` (portable) | Avoid | Index `for` loops |
| Destructuring | No | Explicit assignments |
| Rest / spread (`...`) | No | Manual copy / `push` |
| Default parameters | No | `if (x === undefined) x = …` |
| Template literals `` `a${b}` `` | No | String `+` concatenation |
| Optional chaining `?.` | No | Explicit null checks |
| Nullish coalescing `??` | No | `x !== undefined && x !== null ? x : y` |
| Logical assignment `||=` `&&=` `??=` | No | Expand to statements |
| `BigInt` | No | Numbers / byte arrays |
| Dynamic `import()` | No | `require` / `load` |
| ES modules `import`/`export` on device | No | Only via SDK transpile → `require` |
| Closures capturing outer locals | **No** | Pass state through `event_loop.subscribe` extra args (see below) |
| Most ES library APIs (`JSON`, `Promise`, `Map`, `Set`, `Symbol`, full `Date`, …) | Missing / incomplete | Native modules or roll your own |

### Closures (critical)

mJS does **not** capture outer variables the way browsers do. This pattern fails or behaves incorrectly:

```js
// BAD — do not rely on capturing `counter` or `eventLoop`
let counter = 0;
eventLoop.subscribe(timer, function () {
    counter++;           // outer binding is not a real closure
    if (counter > 5) eventLoop.stop();
});
```

Pass state as extra subscribe arguments and return the next state as an array of the same length:

```js
let eventLoop = require("event_loop");
let timer = eventLoop.timer("periodic", 1000);

eventLoop.subscribe(timer, function (_sub, _item, counter, eventLoop) {
    print("tick", counter);
    if (counter >= 5) {
        eventLoop.stop();
        return;
    }
    return [counter + 1, eventLoop];
}, 0, eventLoop);

eventLoop.run();
```

## SDK TypeScript → on-device JS

When using `@rectum/fz-sdk`:

1. You write TypeScript with `import * as mod from "@rectum/fz-sdk/<module>"`.
2. `tsc` emits CommonJS under `dist/`.
3. `fz-sdk build` bundles with esbuild using a restricted `supported` feature set, prepends `let exports = {};`, rewrites package requires to `@flipperdevices/fz-sdk/…`, and optionally injects `checkSdkCompatibility(major, minor)`.
4. `fz-sdk upload` pushes the file over serial and runs `js <path>`.

Configure this in `fz-sdk.config.json5`:

```json5
{
  build: {
    output: "dist/my-app.js",
    minify: false,
    enforceSdkVersion: true,
  },
  upload: {
    input: "dist/my-app.js",
    output: "/ext/apps/Scripts/my-app.js",
  },
}
```

`minify: true` shrinks the file but makes on-device errors harder to read — leave it off while debugging.

## SDK version and extra features

Rectum currently reports **JS SDK 1.0** (`JS_SDK_MAJOR` / `JS_SDK_MINOR`) and `firmwareVendor === "rectum"` via the `flipper` module.

Extra features Rectum advertises (query with `doesSdkSupport` / `checkSdkFeatures`):

| Feature flag | Meaning |
|--------------|---------|
| `blebeacon` | BLE extra beacon module |
| `i2c` | I²C module |
| `spi` | SPI module |
| `infrared-send` | Infrared transmit APIs |
| `subghz` | Sub-GHz module |
| `usbdisk` | USB mass-storage emulation |
| `vgm` | Video Game Module (IMU) helpers |
| `gui-textinput-illegalsymbols` | Extended text input symbol set |
| `storage-virtual` | Virtual FatFs image mount APIs |
| `usbdisk-createimage` | `usbdisk.createImage` |

Baseline APIs (gui, gpio, storage, serial, badusb, math, notification, event_loop, …) do not need feature flags on Rectum 1.0, but scripts that must also run on older or official firmware should still gate optional APIs.

```js
if (doesSdkSupport(["subghz"])) {
    let subghz = require("subghz");
    // ...
} else {
    print("Sub-GHz JS API not available");
}
```

Do **not** use `flipper.firmwareVendor` to decide feature availability — use the feature APIs above.

## Runtime model

- Scripts are single-threaded and cooperative.
- Long work without returning to `event_loop.run()` blocks UI and timers.
- `delay(ms)` sleeps the JS thread; fine for simple scripts, wrong for interactive GUI (use `event_loop.timer` instead).
- Crashes and `die("message")` stop the script and show the message to the user.
- Modules unload when the script ends (unless a module documents keep-alive behavior, e.g. `blebeacon.keepAlive`).

## Minimal plain script

```js
print("hello rectum");
delay(500);
print(__filename);
```

Save as `/ext/apps/Scripts/hello.js` and run from **Apps → Scripts** or:

```sh
js /ext/apps/Scripts/hello.js
```

## Minimal SDK GUI script (after transpile)

Source TypeScript uses imports; the conceptual on-device shape is:

```js
let eventLoop = require("event_loop");
let gui = require("gui");
let dialog = require("gui/dialog");

let view = dialog.makeWith({
    header: "Hello",
    text: "From Rectum JS",
    center: "OK",
});

eventLoop.subscribe(view.input, function (_sub, button, eventLoop) {
    if (button === "center") eventLoop.stop();
}, eventLoop);

eventLoop.subscribe(gui.viewDispatcher.navigation, function (_sub, _item, eventLoop) {
    eventLoop.stop();
}, eventLoop);

gui.viewDispatcher.switchTo(view);
eventLoop.run();
```

## Further reading

- [About the engine](#js_about_js_engine)
- [Data types](#js_data_types)
- [Built-ins](#js_builtin)
- [Using modules](#js_using_js_modules)
- [Developing with the SDK](#js_developing_apps_using_js_sdk)
- Type declarations: `applications/system/js_app/packages/fz-sdk/**/*.d.ts`
- Examples: `applications/system/js_app/examples/apps/Scripts/`
