// /*
//  * Flaky Network Receiver — Immediate forwarding + NACK gap detection.
//  *
//  * As soon as a frame arrives (first copy wins), it is forwarded to the
//  * harness player. Duplicates are silently dropped via a bitset.
//  *
//  * Additionally, a lightweight gap detector runs on every received packet:
//  * if we notice a missing sequence number that is more than 1 frame old
//  * (but still within the NACK window), we send a NACK via the feedback
//  * channel so the sender can retransmit.
//  */
// #include <arpa/inet.h>
// #include <cstdint>
// #include <cstdlib>
// #include <cstring>
// #include <sys/socket.h>
// #include <unistd.h>
// #include <sys/time.h>

// static constexpr int PAYLOAD_SIZE = 160;

// int main() {
//     // Socket to receive from relay (port 47002)
//     int in_fd = socket(AF_INET, SOCK_DGRAM, 0);
//     struct sockaddr_in in_addr{};
//     in_addr.sin_family = AF_INET;
//     in_addr.sin_port = htons(47002);
//     in_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
//     if (bind(in_fd, reinterpret_cast<sockaddr*>(&in_addr), sizeof(in_addr)) < 0) {
//         return 1;
//     }

//     // Socket to send to harness player (port 47020)
//     int out_fd = socket(AF_INET, SOCK_DGRAM, 0);
//     struct sockaddr_in player{};
//     player.sin_family = AF_INET;
//     player.sin_port = htons(47020);
//     player.sin_addr.s_addr = inet_addr("127.0.0.1");

//     // Socket to send NACKs via feedback path (port 47003 -> relay -> 47004)
//     int nack_fd = socket(AF_INET, SOCK_DGRAM, 0);
//     struct sockaddr_in nack_dest{};
//     nack_dest.sin_family = AF_INET;
//     nack_dest.sin_port = htons(47003);
//     nack_dest.sin_addr.s_addr = inet_addr("127.0.0.1");

//     uint8_t buf[512];
//     uint8_t received[65536] = {};
//     uint8_t nacked[65536] = {};  // track which seqs we've already NACKed
//     uint16_t max_seq_seen = 0;
//     bool started = false;

//     for (;;) {
//         ssize_t n = recvfrom(in_fd, buf, sizeof(buf), 0, nullptr, nullptr);
//         if (n < 2 + PAYLOAD_SIZE) continue;

//         // Parse our wire format: [2-byte BE seq] [160-byte payload]
//         uint16_t net_seq;
//         memcpy(&net_seq, buf, 2);
//         uint16_t seq = ntohs(net_seq);

//         if (!received[seq]) {
//             received[seq] = 1;

//             // Forward to player in harness format: [4-byte BE seq] [160-byte payload]
//             uint8_t out_buf[4 + PAYLOAD_SIZE];
//             uint32_t harness_seq = htonl(static_cast<uint32_t>(seq));
//             memcpy(out_buf, &harness_seq, 4);
//             memcpy(out_buf + 4, buf + 2, PAYLOAD_SIZE);
//             sendto(out_fd, out_buf, sizeof(out_buf), 0,
//                    reinterpret_cast<sockaddr*>(&player), sizeof(player));
//         }

//         // Update max seen and scan for gaps to NACK
//         if (!started || seq > max_seq_seen) {
//             max_seq_seen = seq;
//             started = true;
//         }

//         // Send NACKs for any gaps we see (frames 2+ behind current)
//         // Only NACK once per sequence, and only within a reasonable window
//         if (started && max_seq_seen >= 2) {
//             for (uint16_t gap = (max_seq_seen >= 8 ? max_seq_seen - 8 : 0);
//                  gap < max_seq_seen - 1; ++gap) {
//                 if (!received[gap] && !nacked[gap]) {
//                     nacked[gap] = 1;
//                     uint16_t nack_seq = htons(gap);
//                     sendto(nack_fd, &nack_seq, 2, 0,
//                            reinterpret_cast<sockaddr*>(&nack_dest), sizeof(nack_dest));
//                 }
//             }
//         }
//     }
// }


/*
 * Flaky Network Receiver — Immediate forwarding, duplicate suppression.
 *
 * First copy of each frame wins and is forwarded immediately.
 * No feedback/NACK path — see sender.cpp for rationale.
 */
#include <arpa/inet.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <sys/socket.h>
#include <unistd.h>

static constexpr int PAYLOAD_SIZE = 160;

int main() {
    int in_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in in_addr{};
    in_addr.sin_family = AF_INET;
    in_addr.sin_port = htons(47002);
    in_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(in_fd, reinterpret_cast<sockaddr*>(&in_addr), sizeof(in_addr)) < 0) {
        return 1;
    }

    int out_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in player{};
    player.sin_family = AF_INET;
    player.sin_port = htons(47020);
    player.sin_addr.s_addr = inet_addr("127.0.0.1");

    uint8_t buf[512];
    static uint8_t received[65536] = {};

    for (;;) {
        ssize_t n = recvfrom(in_fd, buf, sizeof(buf), 0, nullptr, nullptr);
        if (n < 2 + PAYLOAD_SIZE) continue;

        uint16_t net_seq;
        memcpy(&net_seq, buf, 2);
        uint16_t seq = ntohs(net_seq);

        if (!received[seq]) {
            received[seq] = 1;
            uint8_t out_buf[4 + PAYLOAD_SIZE];
            uint32_t harness_seq = htonl(static_cast<uint32_t>(seq));
            memcpy(out_buf, &harness_seq, 4);
            memcpy(out_buf + 4, buf + 2, PAYLOAD_SIZE);
            sendto(out_fd, out_buf, sizeof(out_buf), 0,
                   reinterpret_cast<sockaddr*>(&player), sizeof(player));
        }
    }
}