/**
 * test_packet.c - packet.c 를 보드 없이 PC에서 테스트 (담당: C)
 *
 * 저장소 루트에서:
 *   gcc -std=c99 -Wall -I firmware/App tools/c_tests/test_packet.c firmware/App/packet.c -o test_packet
 *   ./test_packet        (Windows: test_packet.exe)
 *
 * 기대값은 pc_visualizer/tests/testParsePacketStream.m 과 같은 예제를 씀
 * -> 여기서 통과하면 MATLAB(buildDataPacket/parsePacketStream)과 바이트가 똑같다는 뜻
 */
#include <stdio.h>
#include <string.h>
#include "packet.h"

static int s_fail;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); s_fail++; } \
                              else { printf("ok  : %s\n", msg); } } while (0)

static void print_hex(const uint8_t *p, int n)
{
    for (int i = 0; i < n; i++) printf("%02X ", p[i]);
    printf("\n");
}

static void test_build(void)
{
    /* MATLAB testSameAsPythonExample: buildDataPacket('L', 0, 0, 100, 200, 300, 0) */
    uint8_t      expected[16] = { 0xAA, 0x55, 'L', 0, 0, 0, 0, 0, 100, 0, 200, 0, 44, 1, 0, 0 };
    fsr_sample_t s = { 100, 200, 300 };
    uint8_t      pkt[PKT_DATA_LEN];

    expected[15] = packet_checksum(&expected[2], 13);
    packet_build_data(pkt, 0, 0, &s, 0);
    print_hex(pkt, 16);
    CHECK(memcmp(pkt, expected, 16) == 0, "build: same bytes as MATLAB buildDataPacket");

    /* MATLAB testSinglePacketFields: 시간 0x01020304 -> 04 03 02 01 */
    fsr_sample_t s2 = { 100, 2000, 4095 };
    packet_build_data(pkt, 7, 0x01020304u, &s2, 5);
    CHECK(pkt[4] == 4 && pkt[5] == 3 && pkt[6] == 2 && pkt[7] == 1, "build: time little endian");
    CHECK(pkt[3] == 7 && pkt[14] == 5, "build: seq / flags position");
    CHECK(pkt[12] == 0xFF && pkt[13] == 0x0F, "build: outer=4095 -> FF 0F");
    CHECK(pkt[15] == packet_checksum(&pkt[2], 13), "build: checksum = XOR of bytes 2..14");
}

static int feed(const uint8_t *bytes, int n, pc_cmd_t *out)
{
    int found = 0;
    for (int i = 0; i < n; i++) {
        if (packet_parse_byte(bytes[i], out)) found++;
    }
    return found;
}

static void test_parse(void)
{
    pc_cmd_t c;
    /* MATLAB buildVibrateCmd(80, 3) = AA 56 01 50 03 52 (01^50^03) */
    uint8_t vib[6] = { 0xAA, 0x56, 0x01, 80, 3, 0x01 ^ 80 ^ 3 };

    memset(&c, 0, sizeof c);
    CHECK(feed(vib, 6, &c) == 1 && c.cmd == CMD_VIBRATE && c.duty_pct == 80 && c.count == 3,
          "parse: vibrate 80% x3");

    uint8_t junk[] = { 0x00, 0x55, 0xAA, 0x13, 0xAA, 0xAA, 0x56, 0x01, 50, 1, 0x01 ^ 50 ^ 1 };
    memset(&c, 0, sizeof c);
    CHECK(feed(junk, (int)sizeof junk, &c) == 1 && c.duty_pct == 50 && c.count == 1,
          "parse: junk + double AA before header");

    uint8_t bad[6] = { 0xAA, 0x56, 0x01, 80, 3, 0x00 };
    CHECK(feed(bad, 6, &c) == 0, "parse: bad checksum rejected");
    CHECK(feed(vib, 6, &c) == 1, "parse: next good packet after bad one");

    uint8_t over[6] = { 0xAA, 0x56, 0x01, 200, 255, 0x01 ^ 200 ^ 255 };
    CHECK(feed(over, 6, &c) == 1 && c.duty_pct == 100 && c.count == CMD_VIB_COUNT_MAX,
          "parse: duty clipped to 100, count clipped to CMD_VIB_COUNT_MAX");

    uint8_t stop[6] = { 0xAA, 0x56, 0x01, 80, 0, 0x01 ^ 80 ^ 0 };
    CHECK(feed(stop, 6, &c) == 1 && c.count == 0, "parse: count 0 (stop)");

    /* 1바이트씩 나눠 들어와도 동작 (실제로는 인터럽트 -> 링버퍼 -> 1바이트씩) */
    int found = 0;
    for (int i = 0; i < 6; i++) found += packet_parse_byte(vib[i], &c);
    CHECK(found == 1, "parse: byte-by-byte");
}

int main(void)
{
    test_build();
    test_parse();
    printf(s_fail ? "\n%d FAILED\n" : "\nALL PASSED\n", s_fail);
    return s_fail ? 1 : 0;
}