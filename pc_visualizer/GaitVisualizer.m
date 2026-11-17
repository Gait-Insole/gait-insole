classdef GaitVisualizer < handle
    %GAITVISUALIZER 보행 분석 깔창 실시간 시각화 (담당 D)
    %
    %   실행:  app = GaitVisualizer;
    %
    %   구조
    %   - 10Hz 타이머 하나가 [포트에서 바이트 읽기 → 파싱 → 좌우 쏠림 판정 → 그래프 갱신]을
    %     순서대로 처리함. 패킷(50Hz × 2)마다 그리지 않으므로 느려지지 않음.
    %   - 계산은 전부 별도 함수에 있음: parsePacketStream, computeCop, updateSeqLoss,
    %     judgeLateralShift, buildVibrateCmd. 이 파일은 화면과 연결 관리만 함.
    %   - 바꿀 수 있는 값은 gaitConfig.m 한 곳에 모여 있음.
    %   - 어느 포트가 어느 발인지는 패킷의 Foot ID('L'/'R')를 보고 자동으로 판별함.
    %   - 버튼: [연결] 포트 열고 화면 갱신 시작 / [시작]·[정지] CSV 기록 / [CSV 저장] 파일로 저장
    %     좌우 쏠림 판정과 진동 전송은 연결되어 있는 동안 항상 동작.

    properties (SetAccess = private, Hidden)
        % ---- 화면 요소 (읽기만 공개: 디버깅·자동 테스트용) ----
        fig
        ddPort1
        ddPort2
        btnRefresh
        btnConnect
        btnStart
        btnStop
        btnSave
        lblRecord
        cbFake
        sldWeight
        lblWeight
        cbErrors
        cbEvents
        axHeat          % 히트맵 축 [왼발 오른발]
        imHeat          % 히트맵 이미지 [왼발 오른발]
        axWave          % 파형 축 [왼발 오른발]
        lnWave          % 파형 선 2x3 (발 x 센서)
        axCop
        lnCop           % COP 궤적 선 [왼발 오른발]
        mkCop           % 현재 COP 점 [왼발 오른발]
        gauge
        lblRatio
        lamps           % 이벤트 램프 2x3 (발 x 이벤트)
        lblStatus       % 발별 상태 줄 [왼발 오른발]
        txtLog
    end

    properties (Access = private)
        cfg                 % gaitConfig() 설정값
        heat                % 히트맵 보간용으로 미리 계산한 값
        tmr                 % 화면 갱신 타이머
        t0                  % 연결한 시각 (tic). 모든 시간(s)은 여기서부터 잼
        connected = false
        links               % 포트(또는 가짜 보드)별 연결 정보 struct 배열
        feet                % 발별 데이터 struct 배열 (1 = 왼발, 2 = 오른발)
        shiftState = []     % judgeLateralShift 상태
        lastRatio = NaN     % 최근 왼발 하중 비율 (0~1)
        recording = false
        recRows             % 기록한 데이터 행 (숫자 행렬, 앞쪽 recCount행만 유효)
        recCount = 0
        recEvents           % 기록 중 보낸 진동 명령
        recStart_s = 0
    end

    properties (Constant, Access = private)
        FOOTS = 'LR'
        FOOT_NAMES = {'왼발', '오른발'}
        SENSOR_NAMES = {'뒤꿈치', '엄지', '새끼'}
        EVENT_SHORT = {'강하게 착지', '안쪽 꺾임', '바깥쪽 꺾임'}
        EVENT_LONG = {'뒤꿈치로 강하게 착지', '발이 안쪽으로 꺾임', '발이 바깥쪽으로 꺾임'}
        FOOT_COLORS = [0.00 0.45 0.74; 0.85 0.33 0.10]
        LAMP_ON = [0.90 0.20 0.20]
        LAMP_OFF = [0.82 0.82 0.82]
        COP_GAP_MM = 80     % COP 그림에서 두 발 뒤꿈치 센서 사이 거리의 절반
        NO_PORT = '(없음)'
        LOG_MAX = 200       % 이벤트 로그 최대 줄 수
        REC_COLS = {'t_s', 'pc_rx_s', 'foot', 'seq', 'time_ms', 'heel', 'inner', 'outer', 'flags'}
    end

    % ================================================================
    methods
        function obj = GaitVisualizer()
            obj.cfg = gaitConfig();
            obj.prepareHeatmap();
            obj.buildUi();
            obj.resetData();
            obj.refreshPorts();
            obj.onFakeChanged();
            obj.updateButtons();
            obj.log('준비됨. 포트 2개를 고르고 [연결]을 누르세요. 보드가 없으면 "가짜 데이터"를 켜고 [연결].');
        end

        function delete(obj)
            obj.disconnect();
            if ~isempty(obj.fig) && isvalid(obj.fig)
                delete(obj.fig);
            end
        end

        function saveCsv(obj, filename)
            % 기록한 데이터를 CSV로 저장. 열 설명은 README.md 참고
            %   t_s     : 공통 시간축 (연결 후 경과 초, 보드 시간을 PC 시간에 맞춘 값)
            %   pc_rx_s : PC가 그 패킷을 읽은 시각 (연결 후 경과 초)
            %   event   : 진동 명령을 보낸 행에만 내용이 있음 (그 행의 센서 열은 비어 있음)
            R = obj.recRows(1:obj.recCount, :);
            T = array2table(R, 'VariableNames', obj.REC_COLS);
            T.foot = string(char(R(:, 3)));
            T.event = strings(height(T), 1);
            if ~isempty(obj.recEvents)
                E = obj.recEvents;
                n = numel(E);
                ev = array2table(nan(n, numel(obj.REC_COLS)), 'VariableNames', obj.REC_COLS);
                ev.t_s = [E.t_s]';
                ev.pc_rx_s = [E.t_s]';
                ev.foot = string({E.foot}');
                ev.event = string({E.event}');
                T = sortrows([T; ev], 't_s');
            end
            writetable(T, filename, 'Encoding', 'UTF-8');
            obj.log(sprintf('CSV 저장: %s (%d행)', filename, height(T)));
        end
    end

    % ================================================================
    % 화면 만들기
    methods (Access = private)
        function buildUi(obj)
            obj.fig = uifigure('Name', '보행 분석 깔창 - 실시간 시각화', 'Position', [60 60 1400 860]);
            obj.fig.CloseRequestFcn = @(~, ~) delete(obj);

            main = uigridlayout(obj.fig, [3 1]);
            main.RowHeight = {30, 30, '1x'};
            main.Padding = [8 8 8 8];
            main.RowSpacing = 6;

            % ---- 1줄: 포트, 연결, 기록 ----
            bar = uigridlayout(main, [1 11]);
            bar.Padding = [0 0 0 0];
            bar.ColumnWidth = {40, 120, 40, 120, 70, 70, 20, 60, 60, 80, '1x'};
            uilabel(bar, 'Text', '포트1', 'HorizontalAlignment', 'right');
            obj.ddPort1 = uidropdown(bar);
            uilabel(bar, 'Text', '포트2', 'HorizontalAlignment', 'right');
            obj.ddPort2 = uidropdown(bar);
            obj.btnRefresh = uibutton(bar, 'Text', '새로고침', 'ButtonPushedFcn', @(~, ~) obj.refreshPorts());
            obj.btnConnect = uibutton(bar, 'Text', '연결', 'ButtonPushedFcn', @(~, ~) obj.onConnect());
            uilabel(bar, 'Text', '');
            obj.btnStart = uibutton(bar, 'Text', '시작', 'ButtonPushedFcn', @(~, ~) obj.onStart());
            obj.btnStop = uibutton(bar, 'Text', '정지', 'ButtonPushedFcn', @(~, ~) obj.onStop());
            obj.btnSave = uibutton(bar, 'Text', 'CSV 저장', 'ButtonPushedFcn', @(~, ~) obj.onSave());
            obj.lblRecord = uilabel(bar, 'Text', '기록 안 함');

            % ---- 2줄: 가짜 데이터 ----
            fake = uigridlayout(main, [1 7]);
            fake.Padding = [0 0 0 0];
            fake.ColumnWidth = {100, 70, 200, 40, 120, 140, '1x'};
            obj.cbFake = uicheckbox(fake, 'Text', '가짜 데이터', 'ValueChangedFcn', @(~, ~) obj.onFakeChanged());
            uilabel(fake, 'Text', '왼발 체중', 'HorizontalAlignment', 'right');
            obj.sldWeight = uislider(fake, 'Limits', [20 80], 'Value', 50, 'MajorTicks', [], 'MinorTicks', [], ...
                'ValueChangingFcn', @(~, e) obj.onWeightChanged(e.Value), ...
                'ValueChangedFcn', @(s, ~) obj.onWeightChanged(s.Value));
            obj.lblWeight = uilabel(fake, 'Text', '50%');
            obj.cbErrors = uicheckbox(fake, 'Text', '손실·깨짐 주입', 'ValueChangedFcn', @(~, ~) obj.applyFakeSettings());
            obj.cbEvents = uicheckbox(fake, 'Text', '이벤트 무작위 발생', 'Value', true, ...
                'ValueChangedFcn', @(~, ~) obj.applyFakeSettings());

            % ---- 본문 2 x 3 ----
            body = uigridlayout(main, [2 3]);
            body.Padding = [0 0 0 0];
            body.ColumnWidth = {'1x', '1x', '1x'};
            body.RowHeight = {'1.15x', '1x'};

            obj.buildHeatmap(body);
            obj.buildWaves(body);
            obj.buildCop(body);
            obj.buildRatioPanel(body);
            obj.buildStatusPanel(body);
        end

        function buildHeatmap(obj, parent)
            c = obj.cfg;
            H = obj.heat;
            p = uipanel(parent, 'Title', '압력 히트맵');
            p.Layout.Row = 1;
            p.Layout.Column = 1;
            g = uigridlayout(p, [1 2]);
            g.Padding = [2 2 2 2];
            obj.axHeat = gobjects(1, 2);
            obj.imHeat = gobjects(1, 2);
            for k = 1:2
                ax = uiaxes(g);
                sx = obj.heatSign(k);
                % 오른발은 좌우를 뒤집어서 그림 (엄지 쪽이 화면 안쪽을 보게)
                obj.imHeat(k) = image(ax, 'XData', sort(sx * H.xs([1 end])), 'YData', H.ys([1 end]), ...
                    'CData', zeros(H.sz), 'CDataMapping', 'scaled', 'AlphaData', obj.heatFlip(k, double(H.mask)));
                hold(ax, 'on');
                ol = c.foot_outline_mm([1:end 1], :);
                plot(ax, sx * ol(:, 1), ol(:, 2), 'k-', 'LineWidth', 1.2);
                plot(ax, sx * c.sensor_xy_mm(:, 1), c.sensor_xy_mm(:, 2), 'wo', ...
                    'MarkerFaceColor', 'k', 'MarkerSize', 6);
                hold(ax, 'off');
                ax.CLim = [0 c.adc_max];
                colormap(ax, turbo);
                ax.YDir = 'normal';
                ax.DataAspectRatio = [1 1 1];
                ax.XLim = sort(sx * H.xs([1 end])) + [-5 5];
                ax.YLim = H.ys([1 end]) + [-5 5];
                ax.XTick = [];
                ax.YTick = [];
                ax.Box = 'off';
                ax.XColor = 'none';
                ax.YColor = 'none';
                ax.Color = 'none';
                title(ax, obj.FOOT_NAMES{k});
                ax.Toolbar.Visible = 'off';
                disableDefaultInteractivity(ax);
                obj.axHeat(k) = ax;
            end
            colorbar(obj.axHeat(2));
        end

        function buildWaves(obj, parent)
            c = obj.cfg;
            p = uipanel(parent, 'Title', '센서별 실시간 파형 (ADC)');
            p.Layout.Row = 1;
            p.Layout.Column = [2 3];
            g = uigridlayout(p, [2 1]);
            g.Padding = [2 2 2 2];
            obj.axWave = gobjects(1, 2);
            obj.lnWave = gobjects(2, 3);
            for k = 1:2
                ax = uiaxes(g);
                hold(ax, 'on');
                for j = 1:3
                    obj.lnWave(k, j) = plot(ax, NaN, NaN, 'LineWidth', 1.2);
                end
                hold(ax, 'off');
                ax.YLim = [0 c.adc_max];
                ax.XLim = [-c.wave_window_s 0];
                ylabel(ax, obj.FOOT_NAMES{k});
                grid(ax, 'on');
                ax.Toolbar.Visible = 'off';
                disableDefaultInteractivity(ax);
                obj.axWave(k) = ax;
            end
            legend(obj.axWave(1), obj.SENSOR_NAMES, 'Location', 'northwest', 'Orientation', 'horizontal');
            xlabel(obj.axWave(2), '시간 (s)');
        end

        function buildCop(obj, parent)
            c = obj.cfg;
            p = uipanel(parent, 'Title', sprintf('압력 중심(COP) 궤적 (최근 %g초)', c.cop_trail_s));
            p.Layout.Row = 2;
            p.Layout.Column = 1;
            g = uigridlayout(p, [1 1]);
            g.Padding = [2 2 2 2];
            ax = uiaxes(g);
            hold(ax, 'on');
            ol = c.foot_outline_mm([1:end 1], :);
            obj.lnCop = gobjects(1, 2);
            obj.mkCop = gobjects(1, 2);
            for k = 1:2
                plot(ax, obj.copX(k, ol(:, 1)), ol(:, 2), '-', 'Color', [0.6 0.6 0.6]);
                plot(ax, obj.copX(k, c.sensor_xy_mm(:, 1)), c.sensor_xy_mm(:, 2), 'o', ...
                    'Color', [0.6 0.6 0.6], 'MarkerSize', 5);
                text(ax, obj.copX(k, 5), min(ol(:, 2)) - 12, obj.FOOT_NAMES{k}, ...
                    'HorizontalAlignment', 'center');
                obj.lnCop(k) = plot(ax, NaN, NaN, '-', 'Color', obj.FOOT_COLORS(k, :), 'LineWidth', 1.5);
                obj.mkCop(k) = plot(ax, NaN, NaN, 'o', 'Color', obj.FOOT_COLORS(k, :), ...
                    'MarkerFaceColor', obj.FOOT_COLORS(k, :), 'MarkerSize', 8);
            end
            hold(ax, 'off');
            ax.DataAspectRatio = [1 1 1];
            ax.XLim = [obj.copX(1, min(ol(:, 1))) - 10, obj.copX(2, min(ol(:, 1))) + 10];
            ax.YLim = [min(ol(:, 2)) - 25, max(ol(:, 2)) + 10];
            ax.XTick = [];
            ax.YTick = [];
            ax.XColor = 'none';
            ax.YColor = 'none';
            ax.Color = 'none';
            ax.Toolbar.Visible = 'off';
            disableDefaultInteractivity(ax);
            obj.axCop = ax;
        end

        function buildRatioPanel(obj, parent)
            c = obj.cfg;
            p = uipanel(parent, 'Title', '좌우 하중 비율');
            p.Layout.Row = 2;
            p.Layout.Column = 2;
            g = uigridlayout(p, [7 4]);
            g.RowHeight = {22, 50, 22, 10, 22, 26, 26};
            g.ColumnWidth = {60, '1x', '1x', '1x'};

            obj.lblRatio = uilabel(g, 'HorizontalAlignment', 'center', 'FontWeight', 'bold');
            obj.lblRatio.Layout.Row = 1;
            obj.lblRatio.Layout.Column = [1 4];

            % 게이지 값 = 오른발 비율 (오른발이 무거우면 바늘이 오른쪽으로). 기준 밖은 빨간색
            th = c.shift_threshold_pct;
            obj.gauge = uigauge(g, 'linear', 'Limits', [0 100], 'Value', 50, 'MajorTicks', 0:10:100, ...
                'ScaleColors', {[1 0.6 0.6], [1 0.6 0.6]}, 'ScaleColorLimits', [0 100 - th; th 100]);
            obj.gauge.Layout.Row = 2;
            obj.gauge.Layout.Column = [1 4];

            hint = uilabel(g, 'Text', sprintf('◀ 왼발 쪽        (최근 %g초 평균, 기준 %g%%)        오른발 쪽 ▶', ...
                c.shift_window_s, th), 'HorizontalAlignment', 'center', 'FontColor', [0.4 0.4 0.4]);
            hint.Layout.Row = 3;
            hint.Layout.Column = [1 4];

            for j = 1:3
                l = uilabel(g, 'Text', obj.EVENT_SHORT{j}, 'HorizontalAlignment', 'center');
                l.Layout.Row = 5;
                l.Layout.Column = j + 1;
            end
            obj.lamps = gobjects(2, 3);
            for k = 1:2
                l = uilabel(g, 'Text', obj.FOOT_NAMES{k});
                l.Layout.Row = 5 + k;
                l.Layout.Column = 1;
                for j = 1:3
                    lp = uilamp(g, 'Color', obj.LAMP_OFF);
                    lp.Layout.Row = 5 + k;
                    lp.Layout.Column = j + 1;
                    obj.lamps(k, j) = lp;
                end
            end
        end

        function buildStatusPanel(obj, parent)
            p = uipanel(parent, 'Title', '상태 로그');
            p.Layout.Row = 2;
            p.Layout.Column = 3;
            g = uigridlayout(p, [3 1]);
            g.RowHeight = {22, 22, '1x'};
            obj.lblStatus = gobjects(1, 2);
            for k = 1:2
                obj.lblStatus(k) = uilabel(g, 'Text', '', 'FontColor', obj.FOOT_COLORS(k, :));
            end
            obj.txtLog = uitextarea(g, 'Editable', 'off', 'Value', {''});
        end

        function prepareHeatmap(obj)
            % 히트맵: 발 윤곽 안 격자점마다 센서 3개 값을 거리 제곱에 반비례하게 섞음(보간).
            % 가중치 W는 센서 위치에만 달려 있으므로 한 번만 계산해 두고, 그릴 때는 W * 센서값만 함.
            c = obj.cfg;
            ol = c.foot_outline_mm;
            step = c.heatmap_step_mm;
            xs = floor(min(ol(:, 1))):step:ceil(max(ol(:, 1)));
            ys = floor(min(ol(:, 2))):step:ceil(max(ol(:, 2)));
            [X, Y] = meshgrid(xs, ys);
            d2 = (X(:) - c.sensor_xy_mm(:, 1)').^2 + (Y(:) - c.sensor_xy_mm(:, 2)').^2;
            w = 1 ./ (d2 + 100);                % +100: 센서 바로 위에서 0으로 나누지 않게
            obj.heat.W = w ./ sum(w, 2);
            obj.heat.xs = xs;
            obj.heat.ys = ys;
            obj.heat.sz = size(X);
            obj.heat.mask = inpolygon(X, Y, ol(:, 1), ol(:, 2));
        end
    end

    % ================================================================
    % 버튼 동작
    methods (Access = private)
        function refreshPorts(obj)
            ports = cellstr(serialportlist("available"));
            items = [{obj.NO_PORT}, ports(:)'];
            dds = {obj.ddPort1, obj.ddPort2};
            for d = 1:2
                prev = dds{d}.Value;
                dds{d}.Items = items;
                if ~isempty(prev) && any(strcmp(items, prev))
                    dds{d}.Value = prev;
                else
                    dds{d}.Value = items{min(d + 1, numel(items))};   % 기본: 첫 번째, 두 번째 포트
                end
            end
        end

        function onFakeChanged(obj)
            obj.applyFakeSettings();
            obj.updateButtons();
        end

        function onWeightChanged(obj, v)
            obj.lblWeight.Text = sprintf('%d%%', round(v));
            obj.applyFakeSettings();
        end

        function applyFakeSettings(obj)
            % 연결 중인 가짜 보드에 화면 설정을 반영 (연결 중에도 바로 바뀜)
            w = obj.sldWeight.Value;
            for i = 1:numel(obj.links)
                fb = obj.links(i).fake;
                if isempty(fb), continue; end
                if fb.foot == 'L', fb.weight_pct = w; else, fb.weight_pct = 100 - w; end
                fb.inject_errors = obj.cbErrors.Value;
                fb.random_events = obj.cbEvents.Value;
            end
        end

        function onConnect(obj)
            if obj.connected
                obj.disconnect();
                obj.log('연결 끊음');
                obj.updateButtons();
                return
            end

            obj.resetData();
            obj.links = GaitVisualizer.emptyLinks();
            if obj.cbFake.Value
                obj.links(1) = GaitVisualizer.newLink('가짜 L', [], FakeBoard('L'));
                obj.links(2) = GaitVisualizer.newLink('가짜 R', [], FakeBoard('R'));
                obj.applyFakeSettings();
            else
                names = unique({obj.ddPort1.Value, obj.ddPort2.Value}, 'stable');
                names(strcmp(names, obj.NO_PORT)) = [];
                if isempty(names)
                    uialert(obj.fig, '포트를 하나 이상 고르세요.', '연결');
                    return
                end
                for i = 1:numel(names)
                    try
                        sp = serialport(names{i}, obj.cfg.baudrate);
                        flush(sp);
                    catch ME
                        obj.closeLinks();
                        uialert(obj.fig, sprintf('%s 를 열 수 없습니다.\n%s', names{i}, ME.message), '연결 실패');
                        return
                    end
                    obj.links(end + 1) = GaitVisualizer.newLink(names{i}, sp, []);
                end
            end

            obj.t0 = tic;
            obj.connected = true;
            obj.tmr = timer('Name', 'GaitVisualizerTick', 'ExecutionMode', 'fixedRate', ...
                'Period', round(1 / obj.cfg.refresh_hz, 3), 'BusyMode', 'drop', ...
                'TimerFcn', @(~, ~) obj.onTick());
            start(obj.tmr);
            obj.log(sprintf('연결: %s', strjoin({obj.links.name}, ', ')));
            obj.updateButtons();
        end

        function disconnect(obj)
            if ~isempty(obj.tmr) && isvalid(obj.tmr)
                stop(obj.tmr);
                delete(obj.tmr);
            end
            obj.tmr = [];
            obj.closeLinks();
            if obj.recording
                obj.recording = false;
                obj.log(sprintf('기록 정지 (연결 끊김): %d행', obj.recCount));
            end
            obj.connected = false;
        end

        function closeLinks(obj)
            for i = 1:numel(obj.links)
                if ~isempty(obj.links(i).sp)
                    delete(obj.links(i).sp);        % 포트 닫기
                end
            end
            obj.links = GaitVisualizer.emptyLinks();
        end

        function onStart(obj)
            obj.recRows = zeros(5000, numel(obj.REC_COLS));
            obj.recCount = 0;
            obj.recEvents = struct('t_s', {}, 'foot', {}, 'event', {});
            obj.recStart_s = toc(obj.t0);
            obj.recording = true;
            obj.log('기록 시작');
            obj.updateButtons();
        end

        function onStop(obj)
            obj.recording = false;
            obj.log(sprintf('기록 정지: %d행', obj.recCount));
            obj.updateButtons();
        end

        function onSave(obj)
            if obj.recCount == 0 && isempty(obj.recEvents)
                uialert(obj.fig, '저장할 기록이 없습니다. [시작]으로 기록부터 하세요.', 'CSV 저장');
                return
            end
            d = obj.cfg.record_dir;
            if ~exist(d, 'dir')
                mkdir(d);
            end
            name = ['gait_' char(datetime('now', 'Format', 'yyyyMMdd_HHmmss')) '.csv'];
            [file, path] = uiputfile('*.csv', 'CSV 저장', fullfile(d, name));
            figure(obj.fig);
            if isequal(file, 0)
                return
            end
            obj.saveCsv(fullfile(path, file));
        end

        function updateButtons(obj)
            on = @(tf) matlab.lang.OnOffSwitchState(tf);
            c = obj.connected;
            fake = obj.cbFake.Value;
            if c, obj.btnConnect.Text = '끊기'; else, obj.btnConnect.Text = '연결'; end
            obj.cbFake.Enable = on(~c);
            obj.ddPort1.Enable = on(~c && ~fake);
            obj.ddPort2.Enable = on(~c && ~fake);
            obj.btnRefresh.Enable = on(~c && ~fake);
            obj.sldWeight.Enable = on(fake);
            obj.cbErrors.Enable = on(fake);
            obj.cbEvents.Enable = on(fake);
            obj.btnStart.Enable = on(c && ~obj.recording);
            obj.btnStop.Enable = on(obj.recording);
            obj.btnSave.Enable = on(~obj.recording && (obj.recCount > 0 || ~isempty(obj.recEvents)));
            if ~obj.recording
                obj.lblRecord.Text = sprintf('기록 안 함 (저장 대기 %d행)', obj.recCount);
            end
        end
    end

    % ================================================================
    % 10Hz 갱신
    methods (Access = private)
        function onTick(obj)
            try
                obj.tick();
            catch ME
                obj.log(sprintf('오류: %s (%s %d번 줄)', ME.message, ME.stack(1).name, ME.stack(1).line));
                stop(obj.tmr);
                obj.log('화면 갱신을 멈췄습니다. [끊기] 후 다시 연결하세요.');
            end
        end

        function tick(obj)
            now_s = toc(obj.t0);
            new_t = {zeros(0, 1), zeros(0, 1)};     % 이번에 새로 들어온 샘플 (발별)
            new_load = new_t;

            % 1. 포트마다 쌓인 바이트를 읽어서 패킷으로 해석
            for i = 1:numel(obj.links)
                bytes = obj.readLink(i, now_s);
                [pkts, obj.links(i).buf] = parsePacketStream([obj.links(i).buf, bytes]);
                if isempty(pkts), continue; end
                for k = 1:2
                    sel = [pkts.foot] == obj.FOOTS(k);
                    if ~any(sel), continue; end
                    obj.assignFoot(i, k);
                    [t, S] = obj.ingest(k, pkts(sel), now_s);
                    new_t{k} = [new_t{k}; t];
                    new_load{k} = [new_load{k}; sum(S, 2)];
                end
            end

            % 2. 좌우 쏠림 판정 → 필요하면 진동 명령
            [send_foot, obj.lastRatio, obj.shiftState] = judgeLateralShift(obj.shiftState, now_s, ...
                new_t{1}, new_load{1}, new_t{2}, new_load{2}, obj.cfg);
            if ~isempty(send_foot)
                obj.sendVibrate(send_foot, now_s);
            end

            % 3. 그리기
            obj.redraw(now_s);
        end

        function bytes = readLink(obj, i, now_s)
            L = obj.links(i);
            bytes = zeros(1, 0, 'uint8');
            if ~isempty(L.fake)
                bytes = L.fake.read(now_s);
            elseif ~isempty(L.sp)
                n = L.sp.NumBytesAvailable;
                if n > 0
                    bytes = uint8(read(L.sp, n, "uint8"));
                end
            end
        end

        function assignFoot(obj, i, k)
            % 포트 i에서 k번 발 패킷이 왔음 → 포트-발 연결을 기록 (처음 한 번만 로그)
            f = obj.FOOTS(k);
            if strcmp(obj.links(i).foot, f), return; end
            others = find(strcmp({obj.links.foot}, f));
            others(others == i) = [];
            if ~isempty(others)
                obj.log(sprintf('경고: %s 와 %s 둘 다 %s 데이터입니다. 보드의 FOOT_ID 설정을 확인하세요.', ...
                    obj.links(others(1)).name, obj.links(i).name, obj.FOOT_NAMES{k}));
            end
            obj.links(i).foot = f;
            obj.feet(k).port = obj.links(i).name;
            obj.log(sprintf('%s → %s 로 인식', obj.links(i).name, obj.FOOT_NAMES{k}));
        end

        function [t, S] = ingest(obj, k, pkts, now_s)
            % 한 발의 새 패킷들을 반영: 시간 정렬, 손실 계산, 이벤트, 그래프 버퍼, 기록
            c = obj.cfg;
            P = gaitProtocol();
            f = obj.feet(k);
            n = numel(pkts);
            time_ms = [pkts.time_ms]';
            S = [[pkts.heel]', [pkts.inner]', [pkts.outer]'];
            flags = [pkts.flags]';

            % 시간 정렬: 보드 시계(time_ms)를 PC 시간축으로 옮김. t = time_ms/1000 + offset_s
            % offset_s는 처음 받은 패킷으로 정하고, 보드 시계가 되돌아가거나(측정 재시작)
            % PC 시계와 어긋나면(지연이 음수이거나 resync_lag_s 이상) 다시 맞춤.
            if ~isnan(f.last_time_ms) && any(diff([f.last_time_ms; time_ms]) < 0)
                f.offset_s = NaN;
                obj.log(sprintf('%s 보드 시간이 되돌아감 (측정 재시작?) → 시간 다시 맞춤', obj.FOOT_NAMES{k}));
            end
            if ~isnan(f.offset_s)
                lag = now_s - (time_ms(end) / 1000 + f.offset_s);
                if lag < 0 || lag > c.resync_lag_s
                    f.offset_s = NaN;
                end
            end
            if isnan(f.offset_s)
                f.offset_s = now_s - time_ms(end) / 1000;
            end
            f.last_time_ms = time_ms(end);
            t = time_ms / 1000 + f.offset_s;

            % 손실률
            [n_rec, n_lost, f.last_seq] = updateSeqLoss(f.last_seq, [pkts.seq]);
            f.received = f.received + n_rec;
            f.lost = f.lost + n_lost;
            f.loss_hist = [f.loss_hist; now_s, n_rec, n_lost];
            f.loss_hist = f.loss_hist(f.loss_hist(:, 1) >= now_s - c.loss_recent_s, :);
            f.last_rx_s = now_s;

            % 이벤트 Flag (램프는 flag_hold_s 동안 켜 둠, 로그는 새로 켜질 때만)
            bits = double([P.FLAG_HEEL_STRIKE, P.FLAG_INVERSION, P.FLAG_EVERSION]);
            for j = 1:3
                if any(bitand(flags, bits(j)))
                    if now_s - f.flag_time(j) > c.flag_hold_s
                        obj.log(sprintf('%s %s', obj.FOOT_NAMES{k}, obj.EVENT_LONG{j}));
                    end
                    f.flag_time(j) = now_s;
                end
            end
            f.calibrated = bitand(flags(end), double(P.FLAG_CALIBRATED)) ~= 0;

            % 그래프 버퍼 (보여줄 시간만큼만 남김)
            f.t = [f.t; t];
            f.s = [f.s; S];
            keep = f.t >= now_s - c.wave_window_s;
            f.t = f.t(keep);
            f.s = f.s(keep, :);
            f.cop = [f.cop; t, computeCop(S, c.sensor_xy_mm, c.cop_min_total)];
            f.cop = f.cop(f.cop(:, 1) >= now_s - c.cop_trail_s, :);

            obj.feet(k) = f;

            if obj.recording
                obj.appendRecord([t, repmat([now_s, double(obj.FOOTS(k))], n, 1), ...
                    [pkts.seq]', time_ms, S, flags]);
            end
        end

        function appendRecord(obj, rows)
            % 행렬을 두 배씩 늘려서 매번 새로 할당하지 않게 함
            n = size(rows, 1);
            need = obj.recCount + n;
            if need > size(obj.recRows, 1)
                obj.recRows(max(need, 2 * size(obj.recRows, 1)), end) = 0;
            end
            obj.recRows(obj.recCount + (1:n), :) = rows;
            obj.recCount = need;
        end

        function sendVibrate(obj, foot, now_s)
            c = obj.cfg;
            k = find(obj.FOOTS == foot);
            cmd = buildVibrateCmd(c.vib_duty_pct, c.vib_duration_ms);
            hex = strjoin(cellstr(dec2hex(cmd)), ' ');
            why = sprintf('%s 쪽으로 쏠림', obj.FOOT_NAMES{k});
            i = find(strcmp({obj.links.foot}, foot), 1);
            if isempty(i)
                obj.log(sprintf('%s → %s 포트를 몰라서 진동 명령을 못 보냄', why, obj.FOOT_NAMES{k}));
                return
            elseif ~isempty(obj.links(i).fake)
                obj.log(sprintf('%s → [가짜] %s 진동 명령 %s', why, obj.FOOT_NAMES{k}, hex));
            else
                write(obj.links(i).sp, cmd, "uint8");
                obj.log(sprintf('%s → %s(%s) 진동 명령 %s', why, obj.FOOT_NAMES{k}, obj.links(i).name, hex));
            end
            if obj.recording
                obj.recEvents(end + 1) = struct('t_s', now_s, 'foot', foot, 'event', ...
                    sprintf('vibrate duty=%d%% duration=%dms', c.vib_duty_pct, c.vib_duration_ms));
            end
        end

        function redraw(obj, now_s)
            c = obj.cfg;
            H = obj.heat;
            for k = 1:2
                f = obj.feet(k);

                % 히트맵 (가장 최근 패킷 값)
                if ~isempty(f.s)
                    v = reshape(H.W * f.s(end, :)', H.sz);
                    obj.imHeat(k).CData = obj.heatFlip(k, v);
                end

                % 파형
                for j = 1:3
                    set(obj.lnWave(k, j), 'XData', f.t, 'YData', f.s(:, j));
                end
                obj.axWave(k).XLim = [now_s - c.wave_window_s, now_s];

                % COP 궤적
                X = obj.copX(k, f.cop(:, 2));
                Y = f.cop(:, 3);
                set(obj.lnCop(k), 'XData', X, 'YData', Y);
                last = find(~isnan(X), 1, 'last');
                if isempty(last)
                    set(obj.mkCop(k), 'XData', NaN, 'YData', NaN);
                else
                    set(obj.mkCop(k), 'XData', X(last), 'YData', Y(last));
                end

                % 이벤트 램프
                for j = 1:3
                    if now_s - f.flag_time(j) <= c.flag_hold_s
                        obj.lamps(k, j).Color = obj.LAMP_ON;
                    else
                        obj.lamps(k, j).Color = obj.LAMP_OFF;
                    end
                end

                obj.lblStatus(k).Text = obj.statusText(k, now_s);
            end

            % 좌우 하중 비율
            r = obj.lastRatio;
            if isnan(r)
                obj.lblRatio.Text = '왼발 –%  |  오른발 –%';
            else
                obj.gauge.Value = 100 * (1 - r);
                obj.lblRatio.Text = sprintf('왼발 %.0f%%  |  오른발 %.0f%%', 100 * r, 100 * (1 - r));
            end

            if obj.recording
                obj.lblRecord.Text = sprintf('● 기록 중 %.0f초 (%d행)', now_s - obj.recStart_s, obj.recCount);
            end
            drawnow limitrate
        end

        function s = statusText(obj, k, now_s)
            c = obj.cfg;
            f = obj.feet(k);
            if isnan(f.last_seq)
                s = sprintf('%s: 수신 대기', obj.FOOT_NAMES{k});
                return
            end
            cum = 100 * f.lost / max(f.received + f.lost, 1);
            rr = sum(f.loss_hist(:, 2));
            rl = sum(f.loss_hist(:, 3));
            recent = 100 * rl / max(rr + rl, 1);
            if f.calibrated, cal = '영점✔'; else, cal = '영점 보정 안 됨'; end
            s = sprintf('%s (%s): 손실 누적 %.1f%% · 최근 %g초 %.1f%% · %s', ...
                obj.FOOT_NAMES{k}, f.port, cum, c.loss_recent_s, recent, cal);
            if now_s - f.last_rx_s > 1
                s = [s ' · 수신 끊김!'];
            end
        end

        function resetData(obj)
            obj.feet = [GaitVisualizer.newFoot(), GaitVisualizer.newFoot()];
            obj.shiftState = [];
            obj.lastRatio = NaN;
            obj.links = GaitVisualizer.emptyLinks();
        end

        function log(obj, msg)
            if isempty(obj.txtLog) || ~isvalid(obj.txtLog), return; end
            line = sprintf('%s  %s', char(datetime('now', 'Format', 'HH:mm:ss')), msg);
            old = obj.txtLog.Value(:);
            old = old(~cellfun(@isempty, old));
            v = [{line}; old];
            obj.txtLog.Value = v(1:min(end, obj.LOG_MAX));
        end

        % ---- 좌표 변환 ----
        function s = heatSign(~, k)
            % 히트맵 화면 x = 왼발은 x 그대로, 오른발은 -x (엄지 쪽이 화면 안쪽)
            s = 1 - 2 * (k == 2);
        end

        function v = heatFlip(~, k, v)
            if k == 2
                v = fliplr(v);
            end
        end

        function X = copX(obj, k, x)
            % COP 그림의 화면 x: 왼발은 왼쪽, 오른발은 오른쪽, 엄지 쪽이 가운데를 향함
            if k == 1
                X = -obj.COP_GAP_MM + x;
            else
                X = obj.COP_GAP_MM - x;
            end
        end
    end

    % ================================================================
    methods (Static, Access = private)
        function L = emptyLinks()
            L = struct('name', {}, 'sp', {}, 'fake', {}, 'buf', {}, 'foot', {});
        end

        function L = newLink(name, sp, fake)
            % 포트 1개(또는 가짜 보드 1개)의 연결 정보. foot은 패킷을 받아 봐야 정해짐
            L = struct('name', name, 'sp', {sp}, 'fake', {fake}, 'buf', zeros(1, 0, 'uint8'), 'foot', '');
        end

        function f = newFoot()
            % 발 1개의 데이터
            f = struct( ...
                'port', '', ...             % 이 발 데이터가 들어오는 포트 이름
                'offset_s', NaN, ...        % 보드 시간 → PC 시간 차이
                'last_time_ms', NaN, ...
                'last_seq', NaN, ...
                'received', 0, ...
                'lost', 0, ...
                'loss_hist', zeros(0, 3), ...   % [PC시각 받은수 빠진수] (최근 loss_recent_s초)
                'last_rx_s', -Inf, ...
                't', zeros(0, 1), ...       % 파형용 시간 (공통 시간축, s)
                's', zeros(0, 3), ...       % 파형용 센서 값 [뒤꿈치 엄지쪽 새끼쪽]
                'cop', zeros(0, 3), ...     % [t x y] (발 좌표계, mm)
                'flag_time', -Inf(1, 3), ...    % 이벤트별 마지막 감지 시각
                'calibrated', false);
        end
    end
end
