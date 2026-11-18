function tests = testLogic
%TESTLOGIC buildVibrateCmd / computeCop / updateSeqLoss / judgeLateralShift 테스트
tests = functiontests(localfunctions);
end

function setupOnce(tc)
tc.applyFixture(matlab.unittest.fixtures.PathFixture(fileparts(fileparts(mfilename('fullpath')))));
end

% ---------------- buildVibrateCmd ----------------
function testVibrateCmdBytes(tc)
% 세기 80% = 0x50, 횟수 3, 체크섬 = 01 ^ 50 ^ 03 = 0x52 (test_packet.c와 같은 예제)
tc.verifyEqual(buildVibrateCmd(80, 3), uint8([0xAA 0x56 0x01 0x50 0x03 0x52]));
end

function testVibrateCmdClamp(tc)
cmd = buildVibrateCmd(150, 99);
tc.verifyEqual(cmd(4), uint8(100));
tc.verifyEqual(cmd(5), uint8(gaitProtocol().CMD_VIB_COUNT_MAX));
cmd = buildVibrateCmd(-5, -1);
tc.verifyEqual(cmd(4:5), uint8([0 0]));
tc.verifyNumElements(cmd, gaitProtocol().CMD_LEN);
end

% ---------------- computeCop ----------------
function testCopHeelOnly(tc)
xy = [0 0; 40 150; -30 130];
tc.verifyEqual(computeCop([1000 0 0], xy, 100), [0 0]);
end

function testCopEqualLoad(tc)
xy = [0 0; 40 150; -30 130];
tc.verifyEqual(computeCop([500 500 500], xy, 100), mean(xy), 'AbsTol', 1e-9);
end

function testCopFootInAir(tc)
xy = [0 0; 40 150; -30 130];
cop = computeCop([10 10 10; 0 0 0; 0 1000 0], xy, 100);
tc.verifyTrue(all(isnan(cop(1, :))));
tc.verifyTrue(all(isnan(cop(2, :))));
tc.verifyEqual(cop(3, :), [40 150]);
end

% ---------------- updateSeqLoss ----------------
function testSeqNoLoss(tc)
[r, l, last] = updateSeqLoss(NaN, 0:9);
tc.verifyEqual([r l last], [10 0 9]);
end

function testSeqGap(tc)
[~, l] = updateSeqLoss(9, [10 13 14]);
tc.verifyEqual(l, 2);
end

function testSeqWrap(tc)
[~, l] = updateSeqLoss(254, [255 0 1]);
tc.verifyEqual(l, 0);
[~, l] = updateSeqLoss(254, [255 2]);
tc.verifyEqual(l, 2);
end

function testSeqDuplicate(tc)
[~, l] = updateSeqLoss(5, [5 6]);
tc.verifyEqual(l, 0);
end

% ---------------- judgeLateralShift ----------------
function cfg = shiftCfg()
cfg = struct('shift_threshold_pct', 60, 'shift_window_s', 3, 'shift_hold_s', 1, ...
             'shift_cooldown_s', 3, 'shift_min_total', 300);
end

function [sent, ratios] = runShift(cfg, load_left, load_right, duration_s)
% 8Hz(0.125초, 소수 오차 없는 간격)로 duration_s초 동안 양발에 일정한 하중을 넣고
% 진동을 보낸 시각을 모음
state = [];
sent = struct('t', {}, 'foot', {});
ratios = [];
for now_s = 0.125:0.125:duration_s
    t = now_s - (0.1:-0.025:0)';                 % 이번 tick에 들어온 패킷 5개
    [f, r, state] = judgeLateralShift(state, now_s, t, repmat(load_left, 5, 1), ...
                                      t, repmat(load_right, 5, 1), cfg);
    ratios(end + 1) = r; %#ok<AGROW>
    if ~isempty(f)
        sent(end + 1) = struct('t', now_s, 'foot', f); %#ok<AGROW>
    end
end
end

function testShiftBalanced(tc)
[sent, ratios] = runShift(shiftCfg(), 1000, 1000, 10);
tc.verifyEmpty(sent);
tc.verifyEqual(ratios(end), 0.5, 'AbsTol', 1e-9);
end

function testShiftLeftHeavy(tc)
% 왼발 70% → 1초 뒤 첫 진동, 이후 쿨다운 3초마다
sent = runShift(shiftCfg(), 700, 300, 8);
tc.verifyEqual({sent.foot}, {'L', 'L', 'L'});
tc.verifyEqual([sent.t], [1.125 4.125 7.125], 'AbsTol', 1e-9);
end

function testShiftRightHeavy(tc)
sent = runShift(shiftCfg(), 300, 700, 2);
tc.verifyEqual({sent.foot}, {'R'});
end

function testShiftBelowThreshold(tc)
sent = runShift(shiftCfg(), 550, 450, 10);
tc.verifyEmpty(sent);
end

function testShiftNotWearing(tc)
% 둘 다 거의 안 밟고 있으면 비율이 치우쳐도 판정 안 함
[sent, ratios] = runShift(shiftCfg(), 100, 10, 5);
tc.verifyEmpty(sent);
tc.verifyTrue(all(isnan(ratios)));
end

function testShiftOneFootMissing(tc)
state = [];
[f, r] = judgeLateralShift(state, 1, 0.9, 1000, [], [], shiftCfg());
tc.verifyEmpty(f);
tc.verifyTrue(isnan(r));
end

function testShiftSideChangeRestartsHold(tc)
% 왼발 쏠림 0.5초 → 오른발 쏠림으로 바뀌면 다시 1초를 기다림
cfg = shiftCfg();
cfg.shift_window_s = 0.1;                       % 평균 창을 tick 간격보다 짧게 해서 바로 바뀌게
state = [];
sent = {};
for now_s = 0.25:0.25:2.5
    if now_s <= 0.5, L = 800; R = 200; else, L = 200; R = 800; end
    [f, ~, state] = judgeLateralShift(state, now_s, now_s, L, now_s, R, cfg);
    if ~isempty(f), sent{end + 1} = sprintf('%s@%.2f', f, now_s); end %#ok<AGROW>
end
tc.verifyEqual(sent, {'R@1.75'});
end

% ---------------- FakeBoard ----------------
function testFakeBoardClean(tc)
fb = FakeBoard('R');
fb.random_events = false;
bytes = fb.read(0);
bytes = [bytes fb.read(2)];                      % 2초 = 100패킷
[p, rest] = parsePacketStream(bytes);
tc.verifyNumElements(p, 100);
tc.verifyEmpty(rest);
[~, lost] = updateSeqLoss(NaN, [p.seq]);
tc.verifyEqual(lost, 0);
tc.verifyTrue(all([p.foot] == 'R'));
tc.verifyEqual(p(1).time_ms, 1234);              % 오른발 시계는 1234ms에서 시작
tc.verifyTrue(all(bitand([p.flags], 8) == 8));   % 영점 보정 완료
end

function testFakeBoardWithErrors(tc)
rng(1);
fb = FakeBoard('L');
fb.inject_errors = true;
fb.read(0);
bytes = fb.read(20);                             % 1000패킷
[p, ~] = parsePacketStream(bytes);
[received, lost] = updateSeqLoss(NaN, [p.seq]);
% 빠짐 2% + 깨짐 2% ≈ 4% 손실. 쓰레기 바이트 때문에 엉뚱한 패킷이 생기지는 않아야 함
tc.verifyGreaterThan(received, 900);
tc.verifyLessThan(received, 990);
tc.verifyEqual(received + lost, 1000, 'AbsTol', 1);
tc.verifyTrue(all([p.foot] == 'L'));
end

function testFakeBoardWeight(tc)
% 체중 비율을 바꾸면 센서 값 크기가 비례해서 바뀜
L = FakeBoard('L'); L.weight_pct = 70; L.random_events = false;
R = FakeBoard('R'); R.weight_pct = 30; R.random_events = false;
L.read(0); R.read(0);
pL = parsePacketStream(L.read(10));
pR = parsePacketStream(R.read(10));
loadL = mean([pL.heel] + [pL.inner] + [pL.outer]);
loadR = mean([pR.heel] + [pR.inner] + [pR.outer]);
tc.verifyEqual(loadL / (loadL + loadR), 0.7, 'AbsTol', 0.02);
end
