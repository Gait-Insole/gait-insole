function cfg = gaitConfig()
%GAITCONFIG 시각화 프로그램 설정값. 아직 안 정해진 값은 전부 여기서만 바꿈
%
%   cfg = gaitConfig();
%   이름 끝에 단위를 붙임 (_mm, _s, _pct, _ms, _hz). 센서·하중 값은 ADC 단위(0~4095).

% ---- 통신 ----
cfg.baudrate = 115200;              % HC-06 설정 (project-plan 4장, 확정)

% ---- 센서 좌표 (COP 계산, 히트맵) ----
% TODO(A·D): 깔창 부착 후 실제 센서 위치로 다시 확인
% 왼발 기준. 원점 = 뒤꿈치 센서 중심, +x = 엄지 쪽(안쪽), +y = 발가락 쪽(앞), 단위 mm
% 오른발은 프로그램이 x 부호만 바꿔서 씀 (docs/hardware.md 4장, data/calibration/sensor_coords.csv)
cfg.sensor_xy_mm = [  0    0       % 뒤꿈치 (heel)
                     40  150       % 엄지 쪽 (inner, 제1중족골두)
                    -30  130 ];    % 새끼 쪽 (outer, 제5중족골두)

% 화면에 그릴 발 윤곽 (왼발, 위와 같은 좌표계, 대략 240mm 발). 모양만 대략 맞으면 됨
cfg.foot_outline_mm = [  0  -36;  18 -32;  32 -15;  36  10;  38  60;  45 110
                        55  150;  52 180;  40 200;  20 207;   0 203; -20 190
                       -38  165; -45 130; -40  80; -35  30; -32 -15; -18 -32 ];

% ---- 좌우 쏠림 판정 ----
% TODO(C·D): 양발 데이터로 기준 결정 (3주차)
% 하중 = 발마다 센서 3개 ADC 값의 합 (ADC→kg 측정표가 나오면 변환 추가)
cfg.shift_threshold_pct = 70;       % 한쪽 하중 비율이 이 % 이상이면 쏠림
cfg.shift_window_s      = 3;        % 최근 몇 초 평균으로 비율을 계산할지
cfg.shift_hold_s        = 2;        % 쏠림이 몇 초 계속되어야 진동을 보낼지
cfg.shift_cooldown_s    = 5;        % 진동을 보낸 뒤 몇 초 동안 다시 보내지 않을지
cfg.shift_min_total     = 300;      % 양발 평균 하중 합이 이보다 작으면(안 신고 있음) 판정 안 함

% ---- 좌우 쏠림 진동 명령 ----
% TODO(B·C·D): 진동 모듈 테스트 후 결정
cfg.vib_duty_pct    = 70;           % 세기 0~100%
cfg.vib_count       = 2;            % 진동 횟수 1~5 (1회 길이·간격은 보드 app_config.h에 고정)

% ---- 화면 ----
cfg.refresh_hz      = 10;           % 화면 갱신 횟수 (초당). 패킷마다 그리지 않음
cfg.wave_window_s   = 5;            % 파형 그래프에 보여줄 시간
cfg.cop_trail_s     = 3;            % COP 궤적을 남길 시간
cfg.cop_min_total   = 200;          % 센서 3개 합이 이보다 작으면 발이 떠 있다고 보고 COP를 안 그림
cfg.flag_hold_s     = 1;            % 이벤트 램프를 켜 둘 시간
cfg.loss_recent_s   = 10;           % "최근 손실률"을 계산할 시간
cfg.heatmap_step_mm = 2;            % 히트맵 격자 간격
cfg.adc_max         = 1000;         % 히트맵·파형 최대값 (220옴 기준 실측 최대 약 650, 0~4095 중 아래쪽만 씀)

% ---- 시간 정렬 ----
% 보드 시계를 PC 시간축으로 옮길 때, 둘이 이 시간 이상 벌어지면 다시 맞춤
cfg.resync_lag_s = 0.5;

% ---- CSV 저장 기본 위치 ----
cfg.record_dir = fullfile(fileparts(fileparts(mfilename('fullpath'))), 'data', 'recordings');
end
