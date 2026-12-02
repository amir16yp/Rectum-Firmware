/**
 * FlipperHTTP example — requires WiFi Dev Board with FlipperHTTP firmware.
 * https://github.com/jblanked/FlipperHTTP
 *
 * Plain mJS (no SDK). For TypeScript apps use:
 *   import * as fhttp from "@rectum/fz-sdk/flipperhttp";
 */

let serial = require("serial");

function includes(text, search) {
    if (text === undefined) return false;
    let n = text.length;
    let m = search.length;
    if (n < m) return false;
    for (let i = 0; i < n; i++) {
        if (text[i] === search[0]) {
            let ok = true;
            for (let j = 1; j < m; j++) {
                if (text[i + j] !== search[j]) {
                    ok = false;
                    break;
                }
            }
            if (ok) return true;
        }
    }
    return false;
}

function send(cmd) {
    serial.write(cmd + "\n");
}

function readLine(ms) {
    let line = serial.readln(ms);
    let i = 5;
    while (line === undefined && i > 0) {
        line = serial.readln(ms);
        i--;
    }
    return line;
}

print("FlipperHTTP demo");
serial.setup("usart", 115200);

send("[PING]");
let pong = readLine(200);
print("ping:", pong);

if (pong !== undefined && includes(pong, "[PONG]")) {
    print("Board OK. Edit this script to save_wifi / GET.");
} else {
    print("No [PONG] — is FlipperHTTP flashed and the board attached?");
}

serial.end();
print("done");
