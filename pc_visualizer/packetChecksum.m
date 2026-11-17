function c = packetChecksum(bytes)
%PACKETCHECKSUM 바이트들을 전부 XOR 한 값 (펌웨어 packet_checksum()과 같음)
c = uint8(0);
for b = uint8(bytes(:))'
    c = bitxor(c, b);
end
end
