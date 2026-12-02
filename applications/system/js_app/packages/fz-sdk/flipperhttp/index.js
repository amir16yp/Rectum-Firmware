/**
 * FlipperHTTP client for the WiFi Developer Board (and compatible ESP32 /
 * Pico W boards flashing https://github.com/jblanked/FlipperHTTP).
 *
 * Talks the bracket UART protocol at 115200 on USART. Pure JS — bundled into
 * SDK apps; depends on the native `serial` module at runtime.
 *
 * API mirrors JBlanked's flipper_http.js (MIT).
 *
 * @module
 */

"use strict";

const serial = require("@rectum/fz-sdk/serial");

function includes(text, search) {
    if (text === undefined || text === null) {
        return false;
    }
    let stringLength = text.length;
    let searchLength = search.length;
    if (stringLength < searchLength) {
        return false;
    }
    for (let i = 0; i < stringLength; i++) {
        if (text[i] === search[0]) {
            let found = true;
            for (let j = 1; j < searchLength; j++) {
                if (text[i + j] !== search[j]) {
                    found = false;
                    break;
                }
            }
            if (found) {
                return true;
            }
        }
    }
    return false;
}

function toString(text) {
    if (text === undefined || text === null) {
        return "";
    }
    if (typeof text === "string") {
        return text;
    }
    let returnText = "";
    for (let i = 0; i < text.length; i++) {
        returnText += text[i];
    }
    return returnText;
}

function sendRaw(data) {
    if (data === undefined || data === null || data === "") {
        return;
    }
    // Board firmware reads newline-terminated commands (same as C FlipperHTTP).
    serial.write(data + "\n");
}

function readData(delayMs) {
    let line = serial.readln(delayMs);
    let i = 5;
    while (line === undefined && i > 0) {
        line = serial.readln(delayMs);
        i--;
    }
    return line;
}

function clearBuffer(searchForSuccess) {
    let data = readData(100);
    let sdata = toString(data);
    let i = 0;
    while (
        i < 5 &&
        data !== undefined &&
        (!searchForSuccess || (searchForSuccess && !includes(sdata, "[SUCCESS]"))) &&
        !includes(sdata, "[ERROR]") &&
        !includes(sdata, "[INFO]") &&
        !includes(sdata, "[PONG]") &&
        !includes(sdata, "[DISCONNECTED]") &&
        !includes(sdata, "[CONNECTED]") &&
        !includes(sdata, "[GET/STARTED]") &&
        !includes(sdata, "[GET/END]")
    ) {
        data = readData(100);
        sdata = toString(data);
        i++;
    }
}

function readUntilMarker(successMarker, endMarker) {
    let response = readData(500);
    if (response === undefined) {
        clearBuffer(false);
        return "";
    }
    let sresponse = toString(response);
    if (includes(sresponse, successMarker)) {
        while (true) {
            let line = readData(500);
            if (line === undefined) {
                continue;
            }
            let sline = toString(line);
            if (sline === endMarker) {
                break;
            }
            clearBuffer(false);
            return sline;
        }
    } else {
        print("HTTP request failed:", sresponse);
    }
    clearBuffer(false);
    return "";
}

function init() {
    serial.setup("usart", 115200);
}

function deinit() {
    serial.end();
}

function sendData(data) {
    sendRaw(data);
}

function connectWifi() {
    sendRaw("[WIFI/CONNECT]");
    let response = readData(500);
    if (response === undefined) {
        return false;
    }
    let sresponse = toString(response);
    clearBuffer(true);
    return (
        includes(sresponse, "[SUCCESS]") ||
        includes(sresponse, "[CONNECTED]") ||
        includes(sresponse, "[INFO]")
    );
}

function disconnectWifi() {
    sendRaw("[WIFI/DISCONNECT]");
    let response = readData(500);
    if (response === undefined) {
        return false;
    }
    let sresponse = toString(response);
    clearBuffer(true);
    return includes(sresponse, "[DISCONNECTED]") || includes(sresponse, "WiFi stop");
}

function ping() {
    sendRaw("[PING]");
    let response = readData(100);
    if (response === undefined) {
        return false;
    }
    clearBuffer(true);
    return includes(toString(response), "[PONG]");
}

function listCommands() {
    sendRaw("[LIST]");
    let response = readData(500);
    if (response === undefined) {
        return "";
    }
    return toString(response);
}

function ledOn() {
    sendRaw("[LED/ON]");
}

function ledOff() {
    sendRaw("[LED/OFF]");
}

function parseJson(key, data) {
    sendRaw('[PARSE]{"key":"' + key + '","data":' + data + "}");
    let response = readData(500);
    if (response === undefined) {
        return "";
    }
    return toString(response);
}

function parseJsonArray(key, index, data) {
    sendRaw('[PARSE/ARRAY]{"key":"' + key + '","index":' + index + ',"data":' + data + "}");
    let response = readData(500);
    if (response === undefined) {
        return "";
    }
    return toString(response);
}

function scanWifi() {
    sendRaw("[WIFI/SCAN]");
    // Scan can take longer than a single line timeout; collect until END if present.
    let first = readData(2000);
    if (first === undefined) {
        return "";
    }
    let sfirst = toString(first);
    if (includes(sfirst, "[GET/SUCCESS]")) {
        let body = "";
        while (true) {
            let line = readData(2000);
            if (line === undefined) {
                break;
            }
            let sline = toString(line);
            if (sline === "[GET/END]") {
                break;
            }
            if (body.length > 0) {
                body += ",";
            }
            body += sline;
        }
        return body;
    }
    return sfirst;
}

function saveWifi(ssid, password) {
    if (ssid === "" || password === "") {
        return false;
    }
    sendRaw('[WIFI/SAVE]{"ssid":"' + ssid + '","password":"' + password + '"}');
    let response = readData(500);
    if (response === undefined) {
        clearBuffer(false);
        return false;
    }
    let sresponse = toString(response);
    if (includes(sresponse, "[SUCCESS]")) {
        clearBuffer(false);
        clearBuffer(false);
        return true;
    }
    print("Failed to save wifi:", sresponse);
    clearBuffer(false);
    return false;
}

function ipAddress() {
    sendRaw("[IP/ADDRESS]");
    let response = readData(500);
    if (response === undefined) {
        return "";
    }
    return toString(response);
}

function ipWifi() {
    sendRaw("[WIFI/IP]");
    let response = readData(500);
    if (response === undefined) {
        return "";
    }
    return toString(response);
}

function getRequest(url) {
    sendRaw("[GET]" + url);
    return readUntilMarker("[GET/SUCCESS]", "[GET/END]");
}

function getRequestWithHeaders(url, headers) {
    sendRaw('[GET/HTTP]{"url":"' + url + '","headers":' + headers + "}");
    return readUntilMarker("[GET/SUCCESS]", "[GET/END]");
}

function getRequestBytes(url, headers) {
    sendRaw('[GET/BYTES]{"url":"' + url + '","headers":' + headers + "}");
    return readUntilMarker("[GET/SUCCESS]", "[GET/END]");
}

function postRequestWithHeaders(url, headers, payload) {
    sendRaw('[POST/HTTP]{"url":"' + url + '","headers":' + headers + ',"payload":' + payload + "}");
    return readUntilMarker("[POST/SUCCESS]", "[POST/END]");
}

function putRequestWithHeaders(url, headers, payload) {
    sendRaw('[PUT/HTTP]{"url":"' + url + '","headers":' + headers + ',"payload":' + payload + "}");
    return readUntilMarker("[PUT/SUCCESS]", "[PUT/END]");
}

function patchRequestWithHeaders(url, headers, payload) {
    sendRaw('[PATCH/HTTP]{"url":"' + url + '","headers":' + headers + ',"payload":' + payload + "}");
    return readUntilMarker("[PATCH/SUCCESS]", "[PATCH/END]");
}

function deleteRequestWithHeaders(url, headers, payload) {
    sendRaw('[DELETE/HTTP]{"url":"' + url + '","headers":' + headers + ',"payload":' + payload + "}");
    return readUntilMarker("[DELETE/SUCCESS]", "[DELETE/END]");
}

function websocketStart(url, port, headers) {
    sendRaw('[SOCKET/START]{"url":"' + url + '","port":' + port + ',"headers":' + headers + "}");
    let response = readData(500);
    if (response === undefined) {
        clearBuffer(false);
        return false;
    }
    let sresponse = toString(response);
    if (!includes(sresponse, "[ERROR]")) {
        clearBuffer(false);
        return true;
    }
    print("WebSocket connection failed");
    clearBuffer(false);
    return false;
}

function websocketStop() {
    sendRaw("[SOCKET/STOP]");
    return true;
}

// snake_case aliases match JBlanked's public JS API / docs.
module.exports = {
    init: init,
    deinit: deinit,
    send_data: sendData,
    read_data: readData,
    clear_buffer: clearBuffer,
    connect_wifi: connectWifi,
    disconnect_wifi: disconnectWifi,
    ping: ping,
    list_commands: listCommands,
    led_on: ledOn,
    led_off: ledOff,
    parse_json: parseJson,
    parse_json_array: parseJsonArray,
    scan_wifi: scanWifi,
    save_wifi: saveWifi,
    ip_address: ipAddress,
    ip_wifi: ipWifi,
    get_request: getRequest,
    get_request_with_headers: getRequestWithHeaders,
    get_request_bytes: getRequestBytes,
    post_request_with_headers: postRequestWithHeaders,
    put_request_with_headers: putRequestWithHeaders,
    patch_request_with_headers: patchRequestWithHeaders,
    delete_request_with_headers: deleteRequestWithHeaders,
    websocket_start: websocketStart,
    websocket_stop: websocketStop,
};
