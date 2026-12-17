# S.H.A.M. — Reliable Transport over UDP

A small TCP-like protocol, S.H.A.M., built on top of UDP sockets. It supports reliable file transfer and a two-way chat mode.

## Features
- **3-way handshake** (SYN → SYN-ACK → ACK) with random initial sequence numbers
- **Sliding window** sender (up to 10 packets in flight, 1024-byte payloads)
- **Cumulative ACKs** and **retransmission on timeout** (500 ms)
- **Out-of-order buffering** on the receiver, with duplicates ignored
- **Flow control** using the receiver's advertised window (`window_size`)
- **4-way close** (FIN → ACK → FIN → ACK)
- **Packet-loss simulation** using an optional `loss_rate` argument
- **MD5 checksum** of the received file, printed by the server
- Optional event logging (set `RUDP_LOG=1`)

## Files
| File | Purpose |
|------|---------|
| `sham.h` | Packet header and flag definitions |
| `logging.h` | Timestamped logging to `client_log.txt` / `server_log.txt` |
| `client.c` | Sender for file mode, peer for chat mode |
| `server.c` | Receiver for file mode, peer for chat mode |
| `Makefile` | Build rules |

### Header (`struct sham_header`, packed, 12 bytes)
| Field | Size | Meaning |
|-------|------|---------|
| `seq_num` | 4 B | Byte sequence number |
| `ack_num` | 4 B | Next byte expected |
| `flags` | 2 B | `SYN=0x1`, `ACK=0x2`, `FIN=0x4`, `FILENAME=0x8` |
| `window_size` | 2 B | Receiver window, in bytes |

## Build
Requires `gcc` and OpenSSL development headers (`libssl-dev`).
```bash
make          # builds ./client and ./server
make clean
```

## Usage

### File transfer
```bash
./server <port> [loss_rate]
./client <server_ip> <port> <input_file> <output_file_name> [loss_rate]
```
Example:
```bash
./server 8080 0.1
./client 127.0.0.1 8080 input.bin received.bin
md5sum input.bin   # compare with the MD5 the server prints
```
The server saves the file under the name the client sends. `loss_rate` is a value from 0.0 to 1.0. In file mode the server drops incoming data packets at that rate.

### Chat
```bash
./server <port> --chat [loss_rate]
./client <server_ip> <port> --chat [loss_rate]
```
Type a message and press Enter to send it. Type `/quit` (or press Ctrl-D) to close the connection with the 4-way close.

### Logging
```bash
RUDP_LOG=1 ./server 8080
RUDP_LOG=1 ./client 127.0.0.1 8080 in.bin out.bin
```
This writes `server_log.txt` and `client_log.txt`, with lines such as `SND DATA SEQ=… LEN=…`, `RCV ACK=…`, `DROP DATA`, `TIMEOUT`, `RETX DATA` and `FLOW WIN UPDATE`.

## Limitations
- Only the data path is reliable. SYN, filename and FIN packets are not retransmitted; their wait loops end after a timeout.
- Chat messages are not acknowledged, so a dropped message is lost.
- The server handles one connection and then exits.
- The client reads the whole input file into memory before sending.
