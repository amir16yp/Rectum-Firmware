# FlipperHTTP / WiFi Developer Board {#js_flipperhttp}

Client for boards running [FlipperHTTP](https://github.com/jblanked/FlipperHTTP) (WiFi Developer Board, Pico W, other ESP32 builds). The Rectum JS SDK ships this as **`@rectum/fz-sdk/flipperhttp`**: pure JavaScript over the native `serial` module (USART @ 115200). It is bundled into SDK apps — not a firmware `.fal` plugin.

## Prerequisites

1. Flash FlipperHTTP onto the WiFi Dev Board (see upstream docs / ESP Flasher).
2. Attach the board to the Flipper GPIO header.
3. Do not use Expansion / other USART consumers at the same time (`init` takes over USART).

## SDK TypeScript

```ts
import * as fhttp from "@rectum/fz-sdk/flipperhttp";

fhttp.init();

if (!fhttp.ping()) {
    print("WiFi board not responding");
    fhttp.deinit();
} else {
    fhttp.save_wifi("your_ssid", "your_password");
    fhttp.connect_wifi();

    let body = fhttp.get_request_with_headers(
        "https://httpbin.org/get",
        '{"Content-Type":"application/json"}',
    );
    print(body);

    fhttp.disconnect_wifi();
    fhttp.deinit();
}
```

## Plain script (no SDK)

Use `serial` and the same bracket commands, or copy `packages/fz-sdk/flipperhttp/index.js` onto the SD card and `load()` it after adjusting the `require` to `require("serial")`. Prefer the SDK path for TypeScript apps.

## API (JBlanked-compatible names)

| Method | Returns | Notes |
|--------|---------|-------|
| `init` / `deinit` | — | USART 115200 setup / teardown |
| `ping` | `bool` | Board alive? |
| `save_wifi(ssid, password)` | `bool` | Store credentials on board |
| `connect_wifi` / `disconnect_wifi` | `bool` | STA associate / leave |
| `scan_wifi` | `string` | AP list |
| `ip_wifi` / `ip_address` | `string` | STA / board IP |
| `list_commands` | `string` | `[LIST]` |
| `led_on` / `led_off` | — | Board LED while busy |
| `get_request(url)` | `string` | Simple GET |
| `get_request_with_headers(url, headers)` | `string` | JSON headers text |
| `post_request_with_headers` / `put_…` / `patch_…` / `delete_…` | `string` | HTTP verbs |
| `get_request_bytes` | `string` | Bytes framing |
| `websocket_start` / `websocket_stop` | `bool` | Socket helpers |
| `parse_json` / `parse_json_array` | `string` | On-board JSON extract |
| `send_data` / `read_data` / `clear_buffer` | — | Low-level UART |

Large responses can OOM mJS — keep payloads small or stream/file on the C side (Web Crawler app).

## See also

- Upstream protocol / firmware: https://github.com/jblanked/FlipperHTTP  
- Example: `applications/system/js_app/examples/apps/Scripts/Examples/flipperhttp.js`
