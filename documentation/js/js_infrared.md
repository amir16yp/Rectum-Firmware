# Infrared module {#js_infrared}

IR transmit APIs. Available when `doesSdkSupport(["infrared-send"])` is true.

```js
let infrared = require("infrared");
```

## sendSignal(protocol, address, command, options?)

Send a protocol-framed signal.

Supported `protocol` strings include: `NEC`, `NECext`, `NEC42`, `NEC42ext`, `Samsung32`, `RC6`, `RC5`, `RC5X`, `SIRC`, `SIRC15`, `SIRC20`, `Kaseikyo`, `RCA`.

`address` and `command` are **numbers**. Flipper `.ir` files often store these as little-endian hex; convert carefully when porting values from those files.

```js
infrared.sendSignal("NEC", 0x00, 0x1A, { times: 2 });
```

`options.repeat` marks a repeat frame; `options.times` repeats the transmission.

## sendRawSignal(timings, startFromMark?, advancedSettings?)

Send raw mark/space timings (microseconds).

```js
infrared.sendRawSignal([9000, 4500, 560, 560, 560, 1690], true, {
    frequency: 38000,
    dutyCycle: 0.33,
});
```

`startFromMark` defaults to `true`.

**See also:** `Examples/infrared-send.js`
