# GUI: button_menu {#js_gui__button_menu}

Vertical button list. Import after `event_loop` and `gui`.

```js
let eventLoop = require("event_loop");
let gui = require("gui");
let buttonMenu = require("gui/button_menu");

let view = buttonMenu.makeWith({ header: "Actions" }, [
    { type: "common", label: "Go" },
    { type: "control", label: "Cancel" },
]);

eventLoop.subscribe(view.input, function (_sub, event, eventLoop) {
    print("index", event.index, "type", event.type);
    eventLoop.stop();
}, eventLoop);

gui.viewDispatcher.switchTo(view);
eventLoop.run();
```

## Props

- `header` — text above the buttons

## Children

`{ type: "common" | "control", label: string }`

## Events

- `input` — `{ index: number, type: InputType }` where `InputType` is `press` | `release` | `short` | `long` | `repeat`
