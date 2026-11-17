function cop = computeCop(S, sensor_xy_mm, min_total)
%COMPUTECOP 압력 중심(COP) = 센서 좌표를 센서 값으로 가중평균
%
%   cop = computeCop(S, cfg.sensor_xy_mm, cfg.cop_min_total);
%   S            : N x 3 센서 값 [뒤꿈치 엄지쪽 새끼쪽] (한 행 = 패킷 하나)
%   sensor_xy_mm : 3 x 2 센서 좌표 [x y] (mm), S와 같은 순서
%   min_total    : 세 값의 합이 이보다 작으면 발이 떠 있다고 보고 NaN
%   cop          : N x 2 [x y] (mm)
S = double(S);
total = sum(S, 2);
cop = (S * sensor_xy_mm) ./ total;
cop(total < min_total | total <= 0, :) = NaN;
end
