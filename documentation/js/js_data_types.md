# Data types {#js_data_types}

Common types in Rectum’s mJS runtime:

| Type | Notes |
|------|--------|
| `string` | Byte string; not UTF-16. Multi-byte UTF-8 is not a first-class model. |
| `number` | IEEE-754 double; no `BigInt`. |
| `boolean` | |
| `undefined` / `null` | |
| `Object` | String-keyed dictionaries. |
| `Array` | Indexable list. Portable methods: `push`, `splice`, `length`. |
| `Function` | First-class; **no** lexical capture of outer locals (see [language guide](#js_language)). |
| `foreign` / `RawPointer` | Opaque native pointer — only pass back into native APIs. |
| `ArrayBuffer` | Raw byte buffer (`byteLength`, `slice`, `getPtr`). |
| Typed arrays | `Uint8Array`, `Int8Array`, `Uint16Array`, `Int16Array`, `Uint32Array`, `Int32Array` wrapping an `ArrayBuffer`. |

There is no reliable portable `JSON`, `Promise`, `Map`, `Set`, or full `Date` implementation. Prefer native modules and explicit byte/string handling.

Constructor-style calls work for typed arrays, e.g. `Uint8Array([1, 2, 3])` or `Uint8Array(buffer)`.
