# PC 시각화 (D) — MATLAB R2026b

양발 보드(GAIT_L, GAIT_R)의 데이터를 블루투스 COM 포트 2개로 받아서 실시간으로 그리고,
좌우 쏠림이면 해당 발 보드로 진동 명령을 보냄. 추가 Toolbox 필요 없음.

## 실행

MATLAB에서 이 폴더(`pc_visualizer/`)로 이동한 뒤:

```matlab
app = GaitVisualizer;
```

- **보드 없이**: `가짜 데이터` 체크 → `[연결]`. 슬라이더로 왼발 체중 비율을 바꾸면 좌우 쏠림 판정을 시험할 수 있음.
- **보드 연결**: Windows 블루투스 설정에서 GAIT_L/GAIT_R 페어링(PIN 1234) → `[새로고침]` → 포트 2개 선택 → `[연결]`.
  블루투스 장치마다 COM 포트가 2개 생기는데, **나가는(Outgoing) 포트**를 고를 것.
  어느 포트가 어느 발인지는 패킷의 Foot ID로 자동 판별됨 (로그에 "COM5 → 왼발 로 인식").
- `[시작]`/`[정지]`: CSV 기록 시작/정지. `[CSV 저장]`: 파일로 저장 (기본 위치 `data/recordings/`).
  좌우 쏠림 판정과 진동 전송은 연결되어 있는 동안 항상 동작함.

## 테스트 (보드 없이)

```matlab
runtests('tests')
```

## 파일

| 파일 | 역할 |
|---|---|
| `GaitVisualizer.m` | 화면 (uifigure 클래스). 10Hz 타이머 하나가 읽기 → 파싱 → 판정 → 그리기를 처리 |
| `gaitConfig.m` | **바꿀 수 있는 값 전부** (센서 좌표, 쏠림 기준, 진동 세기/횟수, 화면 설정) |
| `gaitProtocol.m` | 패킷 상수. `firmware/App/protocol.h`와 값이 같아야 함 |
| `parsePacketStream.m` | 바이트 덩어리 → 패킷 (헤더 + 발 ID + 체크섬으로 확인) |
| `buildDataPacket.m` / `buildVibrateCmd.m` | 데이터 패킷 만들기(테스트용) / 진동 명령 만들기 |
| `packetChecksum.m` | XOR 체크섬 |
| `computeCop.m` | 압력 중심(COP) 계산 |
| `updateSeqLoss.m` | Seq 번호로 빠진 패킷 세기 |
| `judgeLateralShift.m` | 좌우 쏠림 판정 |
| `FakeBoard.m` | 가짜 보드 (실제와 같은 바이트열 생성) |
| `tests/` | 위 함수들의 단위 테스트 |
| `protocol.py` | 예전 Python 버전 패킷 정의. **참고용, 갱신 안 함** |

## 판정 방식 요약

- **하중** = 발마다 센서 3개 ADC 값의 합. 비율 = 왼발 / (왼발 + 오른발)
- 걸을 때는 순간 비율이 0↔100%를 오가므로 **최근 `shift_window_s`초 평균**으로 비율 계산
- 한쪽이 `shift_threshold_pct` 이상인 상태가 `shift_hold_s`초 계속되면 **체중이 더 실린 발**로 진동 명령,
  보낸 뒤 `shift_cooldown_s`초 동안은 다시 안 보냄
- **시간 정렬**: 발마다 `보드 시간 + (PC 시각 − 보드 시간)` 으로 공통 시간축에 맞춤.
  보드 시계가 되돌아가거나 0.5초 이상 어긋나면 다시 맞춤

## CSV 열

| 열 | 내용 |
|---|---|
| `t_s` | 공통 시간축 (연결 후 경과 초) |
| `pc_rx_s` | PC가 그 패킷을 읽은 시각 (연결 후 경과 초) |
| `foot`, `seq`, `time_ms`, `heel`, `inner`, `outer`, `flags` | 패킷 그대로 |
| `event` | 진동 명령을 보낸 행에만 내용이 있음 (이 행의 센서 열은 비어 있음) |
