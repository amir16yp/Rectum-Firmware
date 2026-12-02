/**
 * FlipperHTTP — WiFi Developer Board / ESP32 / Pico W client.
 *
 * Requires FlipperHTTP firmware on the board:
 * https://github.com/jblanked/FlipperHTTP
 *
 * Uses USART @ 115200 via the native `serial` module. This package entry is
 * **pure JavaScript** and is bundled into SDK apps (not a firmware plugin).
 *
 * ```ts
 * import * as fhttp from "@rectum/fz-sdk/flipperhttp";
 *
 * fhttp.init();
 * if (fhttp.ping()) {
 *   fhttp.save_wifi("ssid", "password");
 *   fhttp.connect_wifi();
 *   let body = fhttp.get_request_with_headers(
 *     "https://httpbin.org/get",
 *     '{"Content-Type":"application/json"}',
 *   );
 *   print(body);
 *   fhttp.disconnect_wifi();
 * }
 * fhttp.deinit();
 * ```
 *
 * `headers` / `payload` arguments are JSON text fragments expected by the board
 * protocol (often a JSON object literal as a string).
 *
 * @module
 */

/** Open USART at 115200 for the WiFi board (disables Expansion service). */
export function init(): void;

/** Release the serial port. */
export function deinit(): void;

/** Send a raw FlipperHTTP command/payload (newline appended). */
export function send_data(data: string): void;

/** Read one line from the board, retrying a few times. */
export function read_data(delay_ms: number): string | undefined;

/** Drain stray UART lines after a command. */
export function clear_buffer(search_for_success?: boolean): void;

/** Connect using credentials previously saved on the board. */
export function connect_wifi(): boolean;

/** Disconnect from WiFi. */
export function disconnect_wifi(): boolean;

/** `[PING]` → expect `[PONG]`. Best board-presence check. */
export function ping(): boolean;

/** `[LIST]` available commands. */
export function list_commands(): string;

/** Enable board activity LED. */
export function led_on(): void;

/** Disable board activity LED. */
export function led_off(): void;

/** Ask the board to extract a JSON key (runs on-device parse). */
export function parse_json(key: string, data: string): string;

/** Ask the board to extract a JSON array element. */
export function parse_json_array(key: string, index: number, data: string): string;

/** Scan for access points. */
export function scan_wifi(): string;

/** Persist SSID/password on the board and typically connect. */
export function save_wifi(ssid: string, password: string): boolean;

/** Board's own IP (AP / interface), if reported. */
export function ip_address(): string;

/** STA IP of the connected WiFi network. */
export function ip_wifi(): string;

/** Simple GET (`[GET]<url>`). Returns response body line or `""`. */
export function get_request(url: string): string;

/**
 * GET with headers (`[GET/HTTP]{...}`).
 * @param headers JSON object text, e.g. `'{"Content-Type":"application/json"}'`
 */
export function get_request_with_headers(url: string, headers: string): string;

/** GET returning bytes framing (`[GET/BYTES]`). */
export function get_request_bytes(url: string, headers: string): string;

/**
 * POST with headers + payload.
 * @param payload JSON value text (object/array/string) as required by the board
 */
export function post_request_with_headers(url: string, headers: string, payload: string): string;

export function put_request_with_headers(url: string, headers: string, payload: string): string;

export function patch_request_with_headers(url: string, headers: string, payload: string): string;

export function delete_request_with_headers(url: string, headers: string, payload: string): string;

export function websocket_start(url: string, port: number, headers: string): boolean;

export function websocket_stop(): boolean;
