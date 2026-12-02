# VGM module {#js_vgm}

Helpers for the Flipper **Video Game Module** IMU. Available when `doesSdkSupport(["vgm"])` is true. Methods return `undefined` if the accessory is not present.

```js
let vgm = require("vgm");

print("pitch", vgm.getPitch());
print("roll", vgm.getRoll());
print("yaw", vgm.getYaw());

let delta = vgm.deltaYaw(45, 3000);
print("yaw delta or timeout", delta);
```

## API

| Method | Description |
|--------|-------------|
| `getPitch()` / `getRoll()` / `getYaw()` | Current orientation angles, or `undefined` |
| `deltaYaw(angle, timeoutMs?)` | Block until yaw changes by `angle`, or timeout (default 3000 ms). Returns signed delta, `0` on timeout, or `undefined` if VGM missing |
