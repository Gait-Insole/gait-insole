function cmd = buildVibrateCmd(duty_pct, count)
%BUILDVIBRATECMD PC -> 보드 진동 명령 6바이트: AA 56 01 세기 횟수 체크섬
%
%   cmd = buildVibrateCmd(70, 2);   % 세기 70%로 2번 진동
%   duty_pct : 진동 세기 0~100 (%). 범위 밖이면 0~100으로 자름
%   count    : 진동 횟수 0~P.CMD_VIB_COUNT_MAX. 범위 밖이면 자름. 0이면 보드 진동 즉시 정지
%              1회 길이·간격은 보드에 고정 (firmware/App/app_config.h VIB_ON_MS / VIB_OFF_MS)
%   체크섬   : 2~4번 바이트(명령코드, 세기, 횟수) XOR. 데이터 패킷처럼 헤더 2바이트는 뺌
P = gaitProtocol();
duty  = uint8(min(max(round(duty_pct), 0), 100));
cnt   = uint8(min(max(round(count), 0), P.CMD_VIB_COUNT_MAX));
body  = [P.CMD_VIBRATE, duty, cnt];
cmd   = [P.HEADER0, P.HEADER_CMD, body, packetChecksum(body)];
end
