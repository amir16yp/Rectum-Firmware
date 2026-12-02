# Sub-GHz module {#js_subghz}

Transmit helpers for the Sub-GHz radio. Available when `doesSdkSupport(["subghz"])` is true.

```js
let subghz = require("subghz");

subghz.setup();
subghz.setIdle();
let effective = subghz.setFrequency(433920000);
print("tuned", effective);

subghz.setRx();
print("rssi", subghz.getRssi());
print("state", subghz.getState());
print("external radio?", subghz.isExternal());

subghz.transmitFile("/ext/subghz/example.sub", 1);

subghz.end();
```

## Lifecycle

1. `setup()` — initialize the radio stack for JS use
2. Configure with `setIdle()` then `setFrequency(hz)` (returns the effective Hz)
3. `setRx()` / transmit / idle as needed
4. `end()` — release the radio

## transmitFile(path, repeat?)

Loads a `.sub` file from the SD card and transmits it. `repeat` controls how many times the signal is sent. Returns `true` on success; failures raise a JS error.

## getRssi() / getState() / getFrequency() / isExternal()

- `getRssi()` — number while in RX, otherwise `undefined`
- `getState()` — `"RX"` | `"TX"` | `"IDLE"` | `""`
- `getFrequency()` — currently selected frequency
- `isExternal()` — whether an external radio module is active

Respect local RF regulations. Rectum’s Sub-GHz UI options (region bypass / extended bands) also affect what the hardware will allow; JS cannot override hardware/policy locks by itself.

**See also:** `Examples/subghz.js`
