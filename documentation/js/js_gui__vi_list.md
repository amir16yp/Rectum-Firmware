# GUI: variable item list (`vi_list`) {#js_gui__vi_list}

Settings-style list (Flipper `variable_item_list`).

```js
let eventLoop = require("event_loop");
let gui = require("gui");
let viList = require("gui/vi_list");

let view = viList.make();
view.setChildren([
    { label: "Mode", variants: ["Off", "On", "Auto"] },
    { label: "Speed", variants: ["Slow", "Fast"] },
]);

eventLoop.subscribe(view.valueUpdate, function (_sub, ev) {
    print("item", ev.itemIndex, "value", ev.valueIndex);
});

gui.viewDispatcher.switchTo(view);
eventLoop.run();
```

## Props

None. Rows are children: `{ label: string, variants: string[] }`.

## Events

- `valueUpdate` — `{ itemIndex: number, valueIndex: number }`
