# GUI: menu {#js_gui__menu}

Icon + label list (Flipper “Menu” view). Import after `event_loop` and `gui`.

```js
let eventLoop = require("event_loop");
let gui = require("gui");
let menuView = require("gui/menu");
let icon = require("gui/icon");

let demo = menuView.make();
demo.setChildren([
    { icon: icon.getBuiltin("DolphinWait_59x54"), label: "Wait" },
    { icon: icon.getBuiltin("DolphinMafia_115x62"), label: "Mafia" },
]);

eventLoop.subscribe(demo.chosen, function (_sub, index, eventLoop) {
    print("chose", index);
    eventLoop.stop();
}, eventLoop);

gui.viewDispatcher.switchTo(demo);
eventLoop.run();
```

## Props

None. Entries are **children**: `{ icon: IconData, label: string }`.

Load icons with `gui/icon` → `getBuiltin(name)` or `loadFxbm(path)`.

## Events

- `chosen` — item index (`number`)
