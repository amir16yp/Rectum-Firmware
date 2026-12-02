# I2C module {#js_i2c}

I²C master helpers. Available when `doesSdkSupport(["i2c"])` is true (Rectum includes this feature).

```js
let i2c = require("i2c");
```

Addresses are **7-bit** device addresses as numbers (not left-shifted write/read forms unless your device docs already specify that convention for this API).

## isDeviceReady(address, timeout?)

Probe whether a device ACKs on the bus.

```js
if (i2c.isDeviceReady(0x48, 100)) {
    print("sensor present");
}
```

## write(address, data, timeout?)

Write a `number[]` or `ArrayBuffer`. Returns `true` on success.

```js
i2c.write(0x48, [0x01, 0x00]);
```

## read(address, length, timeout?)

Read `length` bytes. Returns `ArrayBuffer` or `undefined` on failure.

```js
let buf = i2c.read(0x48, 2);
if (buf) {
    let bytes = Uint8Array(buf);
    print(bytes[0], bytes[1]);
}
```

## writeRead(address, writeData, readLength, timeout?)

Combined write-then-read transaction. Returns `ArrayBuffer` or `undefined`.

```js
let result = i2c.writeRead(0x48, [0x00], 2);
```

**See also:** example `applications/system/js_app/examples/apps/Scripts/Examples/i2c.js`
