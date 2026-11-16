"""Packet format shared with firmware.

※ 참고용 (더 이상 갱신하지 않음). PC 프로그램은 MATLAB으로 바뀌었고,
  패킷 상수의 기준은 firmware/App/protocol.h 와 pc_visualizer/gaitProtocol.m 임.

Owner: C (changes need B + C + D agreement)
"""
import struct

# ---- Board -> PC data packet (16 bytes, 50 Hz) ----
PKT_HEADER0 = 0xAA
PKT_HEADER_DATA = 0x55
PKT_DATA_LEN = 16

# Flags bits (byte 14)
FLAG_HEEL_STRIKE = 1 << 0
FLAG_INVERSION = 1 << 1
FLAG_EVERSION = 1 << 2
FLAG_CALIBRATED = 1 << 3

# ---- PC -> Board command packet ----
PKT_HEADER_CMD = 0x56
CMD_VIBRATE = 0x01

# Layout after the 2 header bytes: foot(c) seq(B) time(I) heel inner outer(3H) flags(B) csum(B)
_DATA_BODY = struct.Struct("<cBI3HBB")


def checksum(data: bytes) -> int:
    """XOR of all bytes."""
    x = 0
    for b in data:
        x ^= b
    return x


def parse_data_packet(pkt: bytes):
    """Return dict for one 16-byte packet, or None if invalid.

    TODO(D): add a byte-stream reader that finds AA 55 and slices 16 bytes.
    """
    if len(pkt) != PKT_DATA_LEN or pkt[0] != PKT_HEADER0 or pkt[1] != PKT_HEADER_DATA:
        return None
    if checksum(pkt[2:15]) != pkt[15]:
        return None
    foot, seq, time_ms, heel, inner, outer, flags, _ = _DATA_BODY.unpack(pkt[2:])
    return {
        "foot": foot.decode(),
        "seq": seq,
        "time_ms": time_ms,
        "heel": heel,
        "inner": inner,
        "outer": outer,
        "flags": flags,
    }


def build_vibrate_cmd(duty_pct: int, duration_ms: int) -> bytes:
    """Build PC -> board vibration command (duration in 10 ms units)."""
    body = bytes([CMD_VIBRATE, duty_pct & 0xFF, (duration_ms // 10) & 0xFF])
    return bytes([PKT_HEADER0, PKT_HEADER_CMD]) + body + bytes([checksum(body)])
