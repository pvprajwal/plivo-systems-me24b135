# Flaky Network Sender/Receiver Implementation in C++

## Goal
Rewrite the baseline sender and receiver in C++ to achieve the lowest possible `delay_ms` while keeping deadline misses $\le 1\%$ and bandwidth overhead $\le 2.0\times$.

## Mechanism Design
The system employs **Proactive Forward Error Correction (FEC)** via packed redundant frames, taking advantage of the $2.0\times$ overhead budget. ARQ (retransmissions) is explicitly avoided because cross-network round-trips require a high base `delay_ms`, which ruins our score for "lowest delay wins". 

**Redundancy Offset:**
- We pack `payload[i - OFFSET]` into packet `i`.
- `OFFSET = 1` survives independent packet loss and very short bursts. Delay penalty is $20$ms.
- To stay strictly under the $2.0\times$ bandwidth cap, we skip appending the redundant payload for 1 out of every 16 frames. This guarantees an overhead of $\approx 1.95\times$.
- Sequence numbers will be 2-byte integers.

**Architecture:**
- **Sender (`sender.cpp`)**: A non-blocking `poll()` loop receives frames from the harness. It stores the last $N$ payloads in a ring buffer. When frame $i$ arrives, it constructs a UDP packet containing `(uint16) seq`, `payload[i]`, and `payload[i-OFFSET]` (if $i \not\equiv 0 \pmod{16}$).
- **Receiver (`receiver.cpp`)**: Maintains a boolean array `received[65536]`. For every packet, it parses the sequence number. If the primary payload hasn't been forwarded, it wraps it in the 4-byte harness sequence header and sends it to the player. It then checks if the packet contains a redundant payload. If so, and the redundant frame (`seq - OFFSET`) hasn't been forwarded, it extracts and forwards it. 

## Open Questions for the User
- Should we use `OFFSET = 1` or `OFFSET = 2`? Offset 1 gives a lower playout delay but is more susceptible to burst losses > 20ms. I recommend `OFFSET = 1` for the absolute best delay score if the unknown grading profiles favor low latency over deep burst protection. We can empirically tune this.

## Proposed Changes

### [NEW] `sender.cpp`
Replaces `sender.c`. Uses standard C++ features (`<cstdint>`, `<vector>`, `<cstring>`).

### [NEW] `receiver.cpp`
Replaces `receiver.c`.

### [MODIFY] `Makefile`
Updates compilation to use `g++ -O3` for the `.cpp` files.

## Verification Plan
1. Compile with `make`.
2. Run Profile A with `delay_ms = 55` to ensure validity.
3. Run Profile B with `delay_ms = 100` to evaluate performance on higher jitter profiles.
