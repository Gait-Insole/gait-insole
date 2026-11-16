function [pkts, rest] = parsePacketStream(buf)
%PARSEPACKETSTREAM 받은 바이트 덩어리에서 데이터 패킷을 찾아 해석
%
%   [pkts, rest] = parsePacketStream([rest, newBytes]);
%   pkts : 찾은 패킷 struct 배열. 필드 foot('L'/'R'), seq, time_ms, heel, inner, outer, flags
%   rest : 아직 끝까지 안 온 꼬리 바이트. 다음 호출 때 새 바이트 앞에 붙여서 넘길 것
%
%   센서 값이나 시간 안에도 AA 55가 우연히 나올 수 있으므로 헤더만 보고 자르지 않음.
%   [헤더 AA 55] + [발 ID가 'L'/'R'] + [체크섬 일치] 세 가지가 모두 맞을 때만 패킷으로 인정하고,
%   하나라도 틀리면 1바이트만 밀어서 다시 찾음.
P = gaitProtocol();
N = P.DATA_LEN;
buf = uint8(buf(:)');
n = numel(buf);
pkts = struct('foot', {}, 'seq', {}, 'time_ms', {}, 'heel', {}, 'inner', {}, 'outer', {}, 'flags', {});

i = 1;
while i + N - 1 <= n
    if buf(i) == P.HEADER0 && buf(i + 1) == P.HEADER_DATA
        pkt = buf(i:i + N - 1);
        foot = pkt(P.OFS_FOOT + 1);
        if (foot == 'L' || foot == 'R') && ...
                packetChecksum(pkt(3:P.OFS_FLAGS + 1)) == pkt(P.OFS_CSUM + 1)
            pkts(end + 1) = decode(pkt, P); %#ok<AGROW>
            i = i + N;
            continue
        end
    end
    i = i + 1;
end
rest = buf(i:end);
end

function p = decode(pkt, P)
% 16바이트 패킷 하나를 struct로 (필드 순서는 위 빈 struct와 같아야 함)
a = P.OFS_ADC;
p.foot    = char(pkt(P.OFS_FOOT + 1));
p.seq     = double(pkt(P.OFS_SEQ + 1));
p.time_ms = littleEndian(pkt(P.OFS_TIME + (1:4)));
p.heel    = littleEndian(pkt(a + (1:2)));
p.inner   = littleEndian(pkt(a + (3:4)));
p.outer   = littleEndian(pkt(a + (5:6)));
p.flags   = double(pkt(P.OFS_FLAGS + 1));
end

function v = littleEndian(b)
% little endian 바이트들을 정수로 (PC의 바이트 순서와 상관없이 동작)
% ※ 이름을 le로 하면 MATLAB의 <= 연산자(le)를 가려버리므로 쓰지 말 것
v = sum(double(b) .* 256 .^ (0:numel(b) - 1));
end
