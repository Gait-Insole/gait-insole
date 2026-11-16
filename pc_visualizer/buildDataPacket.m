function pkt = buildDataPacket(foot, seq, time_ms, heel, inner, outer, flags)
%BUILDDATAPACKET 보드가 보내는 16바이트 데이터 패킷을 PC에서 만들기 (가짜 데이터·테스트용)
%
%   pkt = buildDataPacket('L', 0, 0, 100, 200, 300, 0);
%   펌웨어 packet_build_data()와 같은 형식. 숫자는 작은 자리부터(little endian).
P = gaitProtocol();
pkt = zeros(1, P.DATA_LEN, 'uint8');
pkt(1) = P.HEADER0;
pkt(2) = P.HEADER_DATA;
pkt(P.OFS_FOOT + 1)     = uint8(foot);
pkt(P.OFS_SEQ + 1)      = uint8(mod(seq, 256));
pkt(P.OFS_TIME + (1:4)) = leBytes(time_ms, 4);
pkt(P.OFS_ADC + (1:2))  = leBytes(heel, 2);
pkt(P.OFS_ADC + (3:4))  = leBytes(inner, 2);
pkt(P.OFS_ADC + (5:6))  = leBytes(outer, 2);
pkt(P.OFS_FLAGS + 1)    = uint8(flags);
pkt(P.OFS_CSUM + 1)     = packetChecksum(pkt(3:P.OFS_FLAGS + 1));   % 2~14번 바이트 XOR
end

function b = leBytes(v, n)
% 정수 v를 n바이트 little endian으로
v = mod(floor(double(v)), 256^n);
b = zeros(1, n, 'uint8');
for i = 1:n
    b(i) = mod(v, 256);
    v = floor(v / 256);
end
end
