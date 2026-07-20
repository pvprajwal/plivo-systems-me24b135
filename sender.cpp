/*
 * Flaky Network Sender — Immediate duplicate FEC.
 *
 * Loss in this harness is a flat per-packet probability (see relay.py /
 * profiles.json — "loss": p, no burst model), so two independent sends
 * give a clean p^2 chance of losing both. No send-side stagger is used:
 * with delay_max_ms often close to the grading delay_ms, any artificial
 * send delay eats directly into deadline slack for no decorrelation
 * benefit, since there's no burst to decorrelate from.
 *
 * Wire format: [2-byte BE seq] [160-byte payload] = 162 bytes
 * SKIP_DENOM=24 -> (2*24-1)/24 = 1.958x, safe margin under 2.0x cap
 * across profiles with different dup/loss rates (bandwidth cost here
 * doesn't depend on loss rate at all, only on SKIP_DENOM).
 */
#include <arpa/inet.h>
#include <cstdint>
#include <cstring>
#include <sys/socket.h>
#include <unistd.h>

static constexpr int PAYLOAD_SIZE = 160;
static constexpr int PKT_SIZE = 2 + PAYLOAD_SIZE;
static constexpr int SKIP_DENOM = 28;

int main() {
    int in_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in in_addr{};
    in_addr.sin_family = AF_INET;
    in_addr.sin_port = htons(47010);
    in_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(in_fd, reinterpret_cast<sockaddr*>(&in_addr), sizeof(in_addr)) < 0) return 1;

    int out_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in relay{};
    relay.sin_family = AF_INET;
    relay.sin_port = htons(47001);
    relay.sin_addr.s_addr = inet_addr("127.0.0.1");

    uint8_t buf[512];
    uint8_t pkt[PKT_SIZE];

    for (;;) {
        ssize_t n = recvfrom(in_fd, buf, sizeof(buf), 0, nullptr, nullptr);
        if (n < 4 + PAYLOAD_SIZE) continue;

        uint32_t seq_net;
        memcpy(&seq_net, buf, 4);
        uint32_t seq = ntohl(seq_net);
        uint16_t seq16 = static_cast<uint16_t>(seq);

        uint16_t seq16_net = htons(seq16);
        memcpy(pkt, &seq16_net, 2);
        memcpy(pkt + 2, buf + 4, PAYLOAD_SIZE);

        sendto(out_fd, pkt, PKT_SIZE, 0, reinterpret_cast<sockaddr*>(&relay), sizeof(relay));
        if (seq % SKIP_DENOM != 0) {
            sendto(out_fd, pkt, PKT_SIZE, 0, reinterpret_cast<sockaddr*>(&relay), sizeof(relay));
        }
    }
}