# GUI: popup {#js_gui__popup}

Dialog-like view with a built-in timer. The timer starts when `timeout` is assigned.

```js
let eventLoop = require("event_loop");
let gui = require("gui");
let popup = require("gui/popup");

let view = popup.makeWith({
    header: "Done",
    text: "Saved",
    timeout: 1500,
});

eventLoop.subscribe(view.timeout, function (_sub, _item, eventLoop) {
    eventLoop.stop();
}, eventLoop);

gui.viewDispatcher.switchTo(view);
eventLoop.run();
```

## Props

- `header`, `text`, `timeout` (milliseconds)

## Events

- `timeout` — fires when the timer elapses
