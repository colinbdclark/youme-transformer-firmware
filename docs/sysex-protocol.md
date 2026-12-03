# YouMe Transformer SysEx Protocol

SysEx messages can be sent to the USB device port on the YouMe Transformer. The USB host and TRS input will ignore SysEx messages sent to them.

## Messages

| Byte | Value | Field |
|---|---|---|
| 0 | `F0` | Start of Exclusive |
| 1 | `7D` | Manufacturer ID for non-commercial use |
| 2-3 | `59 4D` | "YM" - YouMe device identifier|
| 4 | `01` | Protocol version |
| 5 | `01`-`03` | Command |
| 6 to the second-last | | Payload, packed |
| Last | `F7` | End of Exclusive |

## Packing

Payloads are packed in groups of up to 7 bytes. Each group starts with a header byte. Bit 0 of the header byte is bit 7 of the group's first byte, bit 1 is bit 7 of the second byte, and so on. The group's bytes follow the header byte with bit 7 cleared.

| Unpacked | Packed |
|---|---|
| `80 01 FF 7F 00 81 40` | `25 00 01 7F 7F 00 01 40` |
| `88 09` | `01 08 09` |
| `06 00 00 00` | `00 06 00 00 00` |

## Requests

Numbers are 4 bytes long, with the least significant byte first.

| Command | Request | Payload | Example payload | Example message |
|---|---|---|---|---|
| `01` | Begin | Length of the source in bytes, from 0 to 32747 | `06 00 00 00` | `F0 7D 59 4D 01 01 00 06 00 00 00 F7` |
| `02` | Data | Up to 256 bytes of the source | `76 61 72 20 61 3B` (`var a;`) | `F0 7D 59 4D 01 02 00 76 61 72 20 61 3B F7` |
| `03` | End | CRC-32 of the source, as calculated by zlib | `B7 8C 7D FC` | `F0 7D 59 4D 01 03 0B 37 0C 7D 7C F7` |

## Replies

A YouMe Transformer will reply to each request with the request's command and a one-byte status. For example, its reply to a successful end request is `F0 7D 59 4D 01 03 00 00 F7`.

| Status | Meaning | Replies to |
|---|---|---|
| `00` | Success | Begin, data, or end |
| `01` | Unsupported version, command, or payload | Any request |
| `02` | Out of order: data or end without a begin, data beyond the length, or end before all the data | Data or end |
| `03` | Source longer than 32747 bytes | Begin |
| `04` | Checksum mismatch; the stored script doesn't change | End |
| `05` | Script failed to load; it isn't stored, and the stored script runs again | End |
| `06` | Flash write failed; the new script runs until the next startup | End |

## Examples

Store and run `var a;`:

```
F0 7D 59 4D 01 01 00 06 00 00 00 F7
F0 7D 59 4D 01 02 00 76 61 72 20 61 3B F7
F0 7D 59 4D 01 03 0B 37 0C 7D 7C F7
```

Clear the stored script and run the built-in script:

```
F0 7D 59 4D 01 01 00 00 00 00 00 F7
F0 7D 59 4D 01 03 00 00 00 00 00 F7
```
