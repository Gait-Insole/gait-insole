function cmd = buildVibrateCmd(duty_pct, duration_ms)
%BUILDVIBRATECMD PC -> 보드 진동 명령 6바이트: AA 56 01 세기 시간 체크섬
%
%   cmd = buildVibrateCmd(70, 300);
%   duty_pct    : 진동 세기 0~100 (%). 범위 밖이면 0~100으로 자름
%   duration_ms : 지속 시간 (ms). 패킷에는 10ms 단위 1바이트로 들어가므로 0~2550ms, 10ms 미만은 버림
%   체크섬      : 2~4번 바이트(명령코드, 세기, 시간) XOR. 데이터 패킷처럼 헤더 2바이트는 뺌
P = gaitProtocol();
duty  = uint8(min(max(round(duty_pct), 0), 100));
dur10 = uint8(min(max(floor(duration_ms / 10), 0), 255));
body  = [P.CMD_VIBRATE, duty, dur10];
cmd   = [P.HEADER0, P.HEADER_CMD, body, packetChecksum(body)];
end
