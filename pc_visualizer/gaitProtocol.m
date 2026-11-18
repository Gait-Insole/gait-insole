function P = gaitProtocol()
%GAITPROTOCOL 보드와 PC가 주고받는 패킷 형식 상수 (MATLAB 버전)
%
%   P = gaitProtocol();   % P.HEADER0, P.FLAG_EVERSION ...
%
%   기준 파일: firmware/App/protocol.h (담당 C, 바꾸려면 B·C·D 세 명 합의)
%   ※ protocol.h와 값이 항상 같아야 함. 하나를 바꾸면 둘 다 바꿀 것.
%     (pc_visualizer/protocol.py는 참고용으로만 남아 있고 더 이상 갱신하지 않음)
%   자세한 규격: docs/project-plan.md 4장

% ---- 보드 -> PC 데이터 패킷 (16바이트, 초당 50번) ----
P.HEADER0     = uint8(0xAA);   % 패킷 시작 표시 1번째 바이트
P.HEADER_DATA = uint8(0x55);   % 2번째 바이트: "데이터 패킷"이라는 뜻
P.DATA_LEN    = 16;            % 패킷 전체 길이

% 각 값이 패킷의 몇 번째 바이트에 들어가는지. protocol.h와 똑같이 0부터 셈
% (MATLAB 인덱스로 쓸 때는 +1 할 것. 예: pkt(P.OFS_SEQ + 1))
P.OFS_FOOT  = 2;    % 'L' 또는 'R' (어느 발인지)
P.OFS_SEQ   = 3;    % 순서 번호 0~255 반복. 빠진 패킷을 찾는 데 사용
P.OFS_TIME  = 4;    % 측정 시작 후 경과 시간(ms), 4바이트, 작은 자리부터(little endian)
P.OFS_ADC   = 8;    % 센서 3개 값, 각 2바이트 little endian (뒤꿈치, 엄지 쪽, 새끼 쪽 순서)
P.OFS_FLAGS = 14;   % 감지된 이벤트 (아래 FLAG_ 비트)
P.OFS_CSUM  = 15;   % 체크섬: 2~14번 바이트를 전부 XOR 한 값

% 14번 바이트(Flags)의 각 비트. 여러 개가 동시에 1일 수 있음
P.FLAG_HEEL_STRIKE = uint8(1);   % bit0 뒤꿈치를 너무 세게 디딤
P.FLAG_INVERSION   = uint8(2);   % bit1 발이 안쪽으로 꺾임
P.FLAG_EVERSION    = uint8(4);   % bit2 발이 바깥쪽으로 꺾임
P.FLAG_CALIBRATED  = uint8(8);   % bit3 영점 보정이 끝난 상태

% ---- PC -> 보드 명령 패킷 (좌우 쏠림 진동 명령) ----
% AA 56 | 명령코드 | 세기(0~100%) | 횟수 | 체크섬(2~4번 바이트 XOR)
% 진동 1회 켜짐 시간과 쉬는 간격은 패킷에 없음 -> 보드에 고정 (firmware/App/app_config.h)
P.HEADER_CMD  = uint8(0x56);   % 2번째 바이트: "명령 패킷"이라는 뜻
P.CMD_LEN     = 6;             % AA 56 명령코드 세기 횟수 체크섬
P.CMD_VIBRATE = uint8(0x01);   % 명령코드: 진동
P.CMD_VIB_COUNT_MAX = 5;       % 횟수 최대값. 더 크면 보드가 이 값으로 자름. 0이면 진동 즉시 정지
end
