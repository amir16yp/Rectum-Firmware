# GUI: button_panel {#js_gui__button_panel}

2D button matrix. Import after `event_loop` and `gui`.

```js
let eventLoop = require("event_loop");
let gui = require("gui");
let buttonPanel = require("gui/button_panel");
let icon = require("gui/icon");

let off = icon.getBuiltin("DolphinWait_59x54");
let on = icon.getBuiltin("DolphinMafia_115x62");

let view = buttonPanel.makeWith(
    { matrixSizeX: 2, matrixSizeY: 1 },
    [
        { type: "button", matrixX: 0, matrixY: 0, x: 10, y: 10, icon: off, iconSelected: on },
        { type: "label", x: 10, y: 50, font: "secondary", text: "Pick" },
    ]
);

eventLoop.subscribe(view.input, function (_sub, event, eventLoop) {
    print(event.index, event.type);
    eventLoop.stop();
}, eventLoop);

gui.viewDispatcher.switchTo(view);
eventLoop.run();
```

## Props

- `matrixSizeX` / `matrixSizeY` — navigation grid size

## Children

- Button: `{ type: "button", matrixX, matrixY, x, y, icon, iconSelected }`
- Label: `{ type: "label", x, y, font, text }`
- Icon: `{ type: "icon", icon }`

## Events

- `input` — `{ index: number, type: InputType }`
