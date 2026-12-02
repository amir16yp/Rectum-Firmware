# SPI module {#js_spi}

SPI bus helpers. Available when `doesSdkSupport(["spi"])` is true.

```js
let spi = require("spi");

spi.acquire();
// bus transactions...
spi.release();
```

Always pair `acquire()` / `release()`. Holding the bus across long `delay` calls can starve other firmware components.

## write(data, timeout?)

Write `number[]` or `ArrayBuffer`. Returns `true` on success.

## read(length, timeout?)

Read `length` bytes → `ArrayBuffer` or `undefined`.

## writeRead(data, timeout?)

Full-duplex transfer: writes `data` and returns an `ArrayBuffer` of the same length, or `undefined` on failure.

```js
let spi = require("spi");
spi.acquire();
let rx = spi.writeRead([0x9F, 0x00, 0x00, 0x00]);
spi.release();
if (rx) print(Uint8Array(rx)[1]);
```

**See also:** `Examples/spi.js`
