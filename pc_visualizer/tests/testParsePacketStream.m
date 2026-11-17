function tests = testParsePacketStream
%TESTPARSEPACKETSTREAM parsePacketStream / buildDataPacket 테스트
tests = functiontests(localfunctions);
end

function setupOnce(tc)
tc.applyFixture(matlab.unittest.fixtures.PathFixture(fileparts(fileparts(mfilename('fullpath')))));
end

function testSinglePacketFields(tc)
% 시간 0x01020304 → 바이트 04 03 02 01 (little endian)
pkt = buildDataPacket('R', 7, hex2dec('01020304'), 100, 2000, 4095, 5);
tc.verifyEqual(pkt(5:8), uint8([4 3 2 1]));
[p, rest] = parsePacketStream(pkt);
tc.verifyNumElements(p, 1);
tc.verifyEqual(p.foot, 'R');
tc.verifyEqual(p.seq, 7);
tc.verifyEqual(p.time_ms, hex2dec('01020304'));
tc.verifyEqual([p.heel p.inner p.outer], [100 2000 4095]);
tc.verifyEqual(p.flags, 5);
tc.verifyEmpty(rest);
end

function testSameAsPythonExample(tc)
% HOW_TO_CODE.md 예제와 같은 값: struct.pack("<cBI3HB", b"L", 0, 0, 100, 200, 300, 0)
pkt = buildDataPacket('L', 0, 0, 100, 200, 300, 0);
expected = uint8([0xAA 0x55 'L' 0 0 0 0 0 100 0 200 0 44 1 0 0]);
expected(16) = packetChecksum(expected(3:15));
tc.verifyEqual(pkt, expected);
end

function testSplitAcrossCalls(tc)
% 패킷이 두 번에 나눠 들어와도 이어 붙여서 찾음
a = buildDataPacket('L', 1, 20, 1, 2, 3, 0);
b = buildDataPacket('L', 2, 40, 4, 5, 6, 0);
stream = [a b];
[p1, rest] = parsePacketStream(stream(1:21));
tc.verifyNumElements(p1, 1);
tc.verifyEqual(numel(rest), 5);
[p2, rest] = parsePacketStream([rest stream(22:end)]);
tc.verifyNumElements(p2, 1);
tc.verifyEqual(p2.seq, 2);
tc.verifyEmpty(rest);
end

function testJunkAndFakeHeader(tc)
% 앞에 쓰레기 + 가짜 헤더(AA 55)가 있어도 진짜 패킷만 찾음
pkt = buildDataPacket('L', 3, 60, 10, 20, 30, 0);
junk = uint8([1 2 0xAA 0x55 'L' 9 9 9 0xAA]);
p = parsePacketStream([junk pkt]);
tc.verifyNumElements(p, 1);
tc.verifyEqual(p.seq, 3);
end

function testBadChecksumSkipped(tc)
% 체크섬이 틀린 패킷은 버리고 다음 패킷을 찾음
bad = buildDataPacket('L', 4, 80, 10, 20, 30, 0);
bad(10) = bitxor(bad(10), uint8(1));
good = buildDataPacket('L', 5, 100, 10, 20, 30, 0);
p = parsePacketStream([bad good]);
tc.verifyNumElements(p, 1);
tc.verifyEqual(p.seq, 5);
end

function testHeaderInsideData(tc)
% 시간 값 안에 AA 55가 들어 있는 패킷의 중간부터 받기 시작해도 다음 패킷에 제대로 맞춤
t_with_header = hex2dec('55AA');                 % 바이트로 AA 55 00 00
first = buildDataPacket('L', 6, t_with_header, 10, 20, 30, 0);
tc.verifyEqual(first(5:6), uint8([0xAA 0x55]));
second = buildDataPacket('L', 7, t_with_header + 20, 10, 20, 30, 0);
p = parsePacketStream([first(5:end) second]);
tc.verifyNumElements(p, 1);
tc.verifyEqual(p.seq, 7);
end

function testWrongFootIdRejected(tc)
pkt = buildDataPacket('X', 1, 0, 1, 2, 3, 0);
p = parsePacketStream(pkt);
tc.verifyEmpty(p);
end

function testManyPackets(tc)
stream = zeros(1, 0, 'uint8');
for k = 0:99
    stream = [stream buildDataPacket('R', k, k * 20, k, 2 * k, 3 * k, 0)]; %#ok<AGROW>
end
[p, rest] = parsePacketStream(stream);
tc.verifyNumElements(p, 100);
tc.verifyEqual([p.seq], 0:99);
tc.verifyEmpty(rest);
end
