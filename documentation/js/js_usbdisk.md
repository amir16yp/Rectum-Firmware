# USB disk module {#js_usbdisk}

Emulate a USB mass-storage device backed by an image file on the SD card. Available when `doesSdkSupport(["usbdisk"])` is true. Creating images also needs `usbdisk-createimage`.

```js
let usbdisk = require("usbdisk");

if (doesSdkSupport(["usbdisk-createimage"])) {
    usbdisk.createImage("/ext/usbdisk.img", 8 * 1024 * 1024);
}

usbdisk.start("/ext/usbdisk.img");
while (!usbdisk.wasEjected()) {
    delay(500);
}
usbdisk.stop();
```

## API

| Method | Description |
|--------|-------------|
| `createImage(path, size)` | Create + format a FatFs image (`usbdisk-createimage`) |
| `start(path)` | Present `path` as a USB disk (takes over USB; qFlipper disconnects) |
| `stop()` | Stop emulation |
| `wasEjected()` | Host ejected the disk — typical loop exit condition |

**See also:** `Examples/usbdisk.js`
