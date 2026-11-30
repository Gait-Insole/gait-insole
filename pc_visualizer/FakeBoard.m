classdef FakeBoard < handle
    %FAKEBOARD 보드 없이 테스트하기 위한 가짜 보드
    %
    %   fb = FakeBoard('L');
    %   bytes = fb.read(now_s);   % now_s(초)까지 보드가 보냈을 바이트를 모두 돌려줌
    %
    %   실제 보드처럼 50Hz로 16바이트 패킷 바이트열을 만듦. 화면은 이 바이트를 진짜 포트에서
    %   읽은 것과 똑같이 parsePacketStream()으로 해석하므로 파서까지 함께 테스트됨.
    %   - 약 1초 주기 보행: 뒤꿈치 → 앞꿈치 순서로 눌림, 오른발은 반 주기 늦게
    %   - 오른발 보드 시계는 1234ms 앞서 시작 (양발 시계가 다른 상황 흉내)

    properties
        weight_pct = 50         % 이 발에 실린 체중 비율(%). 화면에서 양발 합이 100이 되게 맞춤
        inject_errors = false   % true면 패킷 빠짐·바이트 깨짐·쓰레기 바이트(가짜 헤더 AA 55 포함)를 섞음
        random_events = true    % true면 착지 때 가끔 뒤꿈치 강타/내번/외번 Flag를 켬
    end

    properties (SetAccess = private)
        foot                    % 'L' 또는 'R'
    end

    properties (Access = private)
        phase_offset            % 보행 주기 시작 위치 (패킷 개수 단위)
        clock0_ms               % 보드 시계 시작값
        start_s = NaN           % 첫 read() 호출 시각
        n_sent = 0              % 지금까지 만든 패킷 수
        seq = 0
    end

    properties (Constant, Access = private)
        PERIOD_MS = 20          % 50Hz
        STEP_PKTS = 50          % 한 걸음 = 50패킷 = 1초
        HEEL_END = 0.35         % 주기 중 뒤꿈치가 눌리는 구간 0 ~ 0.35
        FORE_START = 0.15       % 앞꿈치가 눌리는 구간 0.15 ~ 0.62 (그 뒤는 발이 떠 있음)
        FORE_END = 0.62
        PEAK = 400              % 체중 50%일 때 센서 최대값 (ADC). 220옴 실측: 걸을 때 약 370, 한 발 서기 약 450
        NOISE = 5               % 센서 잡음 크기 (ADC). 실측: 발 뗐을 때 0~9
        ERROR_PROB = 0.02       % 오류 종류별 발생 확률 (패킷당)
        EVENT_PROB = 0.3        % 착지 1번당 이벤트 Flag가 켜질 확률
    end

    methods
        function obj = FakeBoard(foot)
            obj.foot = foot;
            if foot == 'L'
                obj.phase_offset = 0;
                obj.clock0_ms = 0;
            else
                obj.phase_offset = obj.STEP_PKTS / 2;
                obj.clock0_ms = 1234;
            end
        end

        function bytes = read(obj, now_s)
            % now_s 시각까지 보드가 보냈을 패킷을 모두 바이트열로 돌려줌
            if isnan(obj.start_s)
                obj.start_s = now_s;
            end
            n_target = floor((now_s - obj.start_s) * 1000 / obj.PERIOD_MS);
            P = gaitProtocol();
            bytes = zeros(1, 0, 'uint8');
            while obj.n_sent < n_target
                pkt = obj.makePacket(obj.n_sent, P);
                obj.n_sent = obj.n_sent + 1;
                obj.seq = mod(obj.seq + 1, 256);
                if obj.inject_errors
                    r = rand;
                    if r < obj.ERROR_PROB
                        continue                                    % 패킷 통째로 빠짐 (Seq만 건너뜀)
                    elseif r < 2 * obj.ERROR_PROB
                        k = randi([3 P.DATA_LEN]);                  % 바이트 하나 깨짐 → 체크섬으로 걸러져야 함
                        pkt(k) = bitxor(pkt(k), uint8(randi(255)));
                    elseif r < 3 * obj.ERROR_PROB
                        junk = [P.HEADER0, P.HEADER_DATA, uint8(randi(255, 1, 5))];  % 가짜 헤더가 낀 쓰레기
                        bytes = [bytes, junk]; %#ok<AGROW>
                    end
                end
                bytes = [bytes, pkt]; %#ok<AGROW>
            end
        end
    end

    methods (Access = private)
        function pkt = makePacket(obj, k, P)
            % k번째 패킷 (0부터)
            phase_k = mod(k + obj.phase_offset, obj.STEP_PKTS);
            p = phase_k / obj.STEP_PKTS;                            % 보행 주기 위치 0~1
            amp = obj.PEAK * obj.weight_pct / 50;
            heel = amp * bump(p, 0, obj.HEEL_END);
            fore = amp * bump(p, obj.FORE_START, obj.FORE_END);
            s = [heel, 0.55 * fore, 0.45 * fore] + obj.NOISE * randn(1, 3);
            s = min(max(round(s), 0), 4095);

            flags = P.FLAG_CALIBRATED;
            if obj.random_events && phase_k == 0 && rand < obj.EVENT_PROB   % 착지 순간
                bits = [P.FLAG_HEEL_STRIKE, P.FLAG_INVERSION, P.FLAG_EVERSION];
                flags = bitor(flags, bits(randi(3)));
            end
            pkt = buildDataPacket(obj.foot, obj.seq, obj.clock0_ms + k * obj.PERIOD_MS, ...
                                  s(1), s(2), s(3), flags);
        end
    end
end

function y = bump(p, a, b)
% a~b 구간에서 0 → 1 → 0 으로 부드럽게 오르내리는 모양
y = 0;
if p >= a && p <= b
    y = sin(pi * (p - a) / (b - a))^2;
end
end
