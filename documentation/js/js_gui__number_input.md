# GUI: number_input {#js_gui__number_input}

Numeric entry keyboard.

```js
let eventLoop = require("event_loop");
let gui = require("gui");
let numberInput = require("gui/number_input");

let view = numberInput.makeWith({
    header: "Count",
    minValue: 0,
    maxValue: 100,
    defaultValue: 10,
});

eventLoop.subscribe(view.input, function (_sub, value, eventLoop) {
    print("got", value);
    eventLoop.stop();
}, eventLoop);

gui.viewDispatcher.switchTo(view);
eventLoop.run();
```

## Props

- `header`, `minValue`, `maxValue`, `defaultValue`

## Events

- `input` — entered `number`
