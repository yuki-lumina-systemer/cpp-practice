# TCP Server (C++)

This project implements a simple TCP server using `select()`.

## Key Concepts

- TCP is a byte stream (no message boundaries)
- Message framing is handled at the application level
- Length-header protocol (4-byte header + payload)

## Design

Each connection maintains its own state:

- `acc` : accumulated unread bytes
- `has_len` : whether message length is known
- `need` : total payload size

The `on_recv` function acts as a state machine
that reconstructs complete messages from the TCP stream.

## Status

This implementation correctly handles:
- partial recv
- multiple messages in one recv
- message reconstruction across multiple recv calls