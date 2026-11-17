function [n_received, n_lost, last_seq] = updateSeqLoss(last_seq, seqs)
%UPDATESEQLOSS Seq 번호(0~255 반복)로 빠진 패킷 수 세기
%
%   [n_received, n_lost, last_seq] = updateSeqLoss(last_seq, [pkts.seq]);
%   last_seq : 직전에 받은 Seq (처음이면 NaN)
%   seqs     : 이번에 받은 Seq들 (받은 순서대로)
%   n_lost   : 중간에 빠진 패킷 수. 예) 직전 254, 이번 255, 2 → 0, 1이 빠졌으므로 2
%
%   같은 번호가 또 오면(중복) 빠진 것으로 세지 않음.
%   ※ 256개 이상 한꺼번에 빠지면(50Hz에서 5초 넘게 끊김) 정확히 셀 수 없음.
n_received = numel(seqs);
n_lost = 0;
for s = double(seqs(:))'
    if ~isnan(last_seq)
        gap = mod(s - last_seq, 256);   % 정상이면 1
        if gap > 1
            n_lost = n_lost + gap - 1;
        end
    end
    last_seq = s;
end
end
