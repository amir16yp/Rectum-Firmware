# BLE beacon module {#js_blebeacon}

Drive the BLE extra beacon. Available when `doesSdkSupport(["blebeacon"])` is true.

```js
let ble = require("blebeacon");

let mac = Uint8Array([0x11, 0x22, 0x33, 0x44, 0x55, 0x66]);
ble.setConfig(mac, 0x1F, 100, 200);

let adv = Uint8Array([0x02, 0x01, 0x06]);
ble.setData(adv);

ble.keepAlive(false);
ble.start();
print("active?", ble.isActive());
delay(5000);
ble.stop();
```

## API

| Method | Description |
|--------|-------------|
| `setConfig(mac, power?, minInterval?, maxInterval?)` | MAC as `Uint8Array`; `power` uses GapAdvPowerLevel (`0x00` −40 dBm … `0x1F` +6 dBm) |
| `setData(data)` | Advertisement payload (`Uint8Array`) |
| `start()` / `stop()` | Begin / end advertising |
| `isActive()` | Whether the beacon is running |
| `keepAlive(keep)` | If `true`, beacon may continue after the script exits |

**See also:** `Examples/blebeacon.js`
