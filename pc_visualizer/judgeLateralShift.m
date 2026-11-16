function [send_foot, ratio_left, state] = judgeLateralShift(state, now_s, t_left, load_left, t_right, load_right, cfg)
%JUDGELATERALSHIFT 좌우 쏠림 판정 (양발 하중 비율)
%
%   [send_foot, ratio_left, state] = judgeLateralShift(state, now_s, tL, loadL, tR, loadR, cfg);
%
%   걸을 때는 한 발씩 들기 때문에 순간 비율은 0%↔100%를 계속 오감.
%   그래서 최근 cfg.shift_window_s초 동안의 발별 평균 하중으로 비율을 계산하고,
%   한쪽 비율이 cfg.shift_threshold_pct 이상인 상태가 cfg.shift_hold_s초 계속되면
%   체중이 더 실린 발로 진동을 보내라고 알려줌.
%   보낸 뒤 cfg.shift_cooldown_s초 동안은 다시 보내지 않음 (쏠림이 계속되면 그 뒤 또 보냄).
%
%   입력  state              : 직전 호출이 돌려준 state (처음에는 [])
%         now_s              : 현재 시각 (s)
%         t_left, load_left  : 이번에 새로 들어온 왼발 샘플의 시각(s)과 하중(센서 3개 합)
%         t_right, load_right: 오른발, 같은 방식 (새 샘플이 없으면 [])
%   출력  send_foot  : 진동을 보낼 발 'L' / 'R', 보내지 않으면 ''
%         ratio_left : 왼발 하중 비율 0~1 (판정할 데이터가 부족하면 NaN)

if isempty(state)
    state = struct('hist_left', zeros(0, 2), 'hist_right', zeros(0, 2), ...
                   'over_since', NaN, 'over_foot', '', 'last_sent', -Inf);
end
send_foot = '';
ratio_left = NaN;

% 최근 window초 샘플만 남김
t0 = now_s - cfg.shift_window_s;
state.hist_left  = keepRecent([state.hist_left;  t_left(:),  load_left(:)],  t0);
state.hist_right = keepRecent([state.hist_right; t_right(:), load_right(:)], t0);

% 한쪽 데이터가 없거나 둘 다 거의 안 밟고 있으면 판정하지 않음
if isempty(state.hist_left) || isempty(state.hist_right)
    state = clearOver(state);
    return
end
mean_left  = mean(state.hist_left(:, 2));
mean_right = mean(state.hist_right(:, 2));
if mean_left + mean_right < cfg.shift_min_total
    state = clearOver(state);
    return
end
ratio_left = mean_left / (mean_left + mean_right);

if ratio_left >= 0.5
    heavy_foot = 'L';
    heavy_pct = 100 * ratio_left;
else
    heavy_foot = 'R';
    heavy_pct = 100 * (1 - ratio_left);
end

if heavy_pct < cfg.shift_threshold_pct
    state = clearOver(state);
    return
end

% 쏠림이 처음 시작됐거나 반대쪽으로 바뀌었으면 시간을 새로 잼
if isnan(state.over_since) || ~strcmp(state.over_foot, heavy_foot)
    state.over_since = now_s;
    state.over_foot = heavy_foot;
end
if now_s - state.over_since >= cfg.shift_hold_s && now_s - state.last_sent >= cfg.shift_cooldown_s
    send_foot = heavy_foot;
    state.last_sent = now_s;
end
end

function h = keepRecent(h, t0)
h = h(h(:, 1) >= t0, :);
end

function state = clearOver(state)
state.over_since = NaN;
state.over_foot = '';
end
