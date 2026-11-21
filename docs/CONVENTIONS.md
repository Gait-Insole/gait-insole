# 코드 규칙

## 이름
| 대상 | 규칙 | 예 |
|---|---|---|
| C 함수 | `모듈명_동사` snake_case | `fsr_read()`, `vib_pulse()` |
| C 상수/매크로 | 대문자 + 모듈 접두어 | `FSR_CH_HEEL`, `PKT_HEADER0` |
| C 타입 | `_t` 접미어 | `fsr_sample_t`, `pc_cmd_t` |
| 파일 내부 전역 | `static` + `s_` 접두어 | `s_seq` |
| 단위 | 변수명 끝에 | `time_ms`, `duty_pct`, `load_g` |
| MATLAB 함수 | camelCase, 파일 하나에 공개 함수 하나 | `parsePacketStream()`, `computeCop()` |
| MATLAB 클래스 | PascalCase | `GaitVisualizer`, `FakeBoard` |
| MATLAB 설정·패킷 필드 | snake_case + 단위 | `cfg.shift_threshold_pct`, `p.time_ms` |

## 모듈
- 모듈마다 `App/xxx.c` + `App/xxx.h`. 외부에 공개할 것만 `.h`에 선언.
- `gait.c`, `packet.c`는 stm32/StdPeriph 헤더 금지 (PC에서 테스트 가능하게). 설정값은 `app_config.h`만 include.
- 패킷 상수는 `App/protocol.h` 와 `pc_visualizer/gaitProtocol.m` 두 곳만. 바꿀 땐 둘 다. (`pc_visualizer/protocol.py`는 참고용, 갱신 안 함)

## 헤더별 함수 목록 (`firmware/App/`)
> `.h` = 팀원끼리의 약속. 함수 이름·인자를 바꾸려면 **구현하는 사람 + 쓰는 사람**이 합의 후 수정.
> 지금은 전부 `app.c`가 호출함.

| 헤더 | 함수 | 하는 일 | 구현 |
|---|---|---|---|
| `fsr.h` | `void fsr_init(void)` | ADC + DMA + 핀 초기화 | B |
| | `void fsr_read(fsr_sample_t *out)` | 센서 3개 최신값(영점 뺀 값) 복사 | B |
| | `void fsr_calibrate_zero(void)` | 지금 값을 영점으로 저장 | B |
| `vib.h` | `void vib_init(void)` | PWM(TIM4) + 핀 초기화 | B |
| | `void vib_pulse(uint8_t duty_pct, uint16_t duration_ms)` | 세기 %로 진동, 시간 지나면 자동 정지 | B |
| | `void vib_pattern(uint8_t duty_pct, uint8_t count)` | 세기 %로 `count`번 진동 (1회 길이·간격은 `app_config.h`의 `VIB_ON_MS`/`VIB_OFF_MS`), 0이면 정지 | B |
| | `void vib_stop(void)` | 즉시 정지 | B |
| | `void vib_update(void)` | 20ms마다 호출, 남은 시간·켜짐/꺼짐 반복 관리 | B |
| `button.h` | `void button_init(void)` | 버튼 핀 + EXTI + NVIC 초기화 | B |
| | `uint8_t button_take_press(void)` | 눌렸으면 1 (한 번 읽으면 0으로) | B |
| `bt.h` | `void bt_init(void)` | USART1 + 수신 인터럽트 초기화 | C |
| | `void bt_send(const uint8_t *data, uint16_t len)` | 바이트 전송 (다 보낼 때까지 대기) | C |
| | `uint8_t bt_read_byte(uint8_t *out)` | 받은 바이트 1개 꺼내기 (있으면 1) | C |
| `packet.h` | `void packet_build_data(uint8_t out[16], uint8_t seq, uint32_t time_ms, const fsr_sample_t *s, uint8_t flags)` | 16바이트 데이터 패킷 만들기 | C |
| | `uint8_t packet_parse_byte(uint8_t b, pc_cmd_t *out)` | PC 명령 1바이트씩 해석, 완성되면 1 | C |
| | `uint8_t packet_checksum(const uint8_t *data, uint16_t len)` | XOR 체크섬 | C |
| `gait.h` | `void gait_init(void)` | 판정 상태 초기화 | C |
| | `uint8_t gait_update(const fsr_sample_t *s, uint32_t time_ms)` | 20ms마다 호출, 감지된 `FLAG_*` 반환 (없으면 0) | C |
| `app.h` | `void app_init(void)` | 모든 모듈 초기화 (`main`에서 1번) | B |
| | `void app_loop(void)` | 버튼·PC명령 확인, 20ms마다 측정/판정/전송 (`main`에서 반복) | B |

### 공용 타입
| 타입 | 정의된 곳 | 내용 |
|---|---|---|
| `fsr_sample_t` | `fsr.h` | `heel`, `inner`(엄지 쪽), `outer`(새끼 쪽) — 각 `uint16_t` 0~4095 |
| `pc_cmd_t` | `packet.h` | `cmd`, `duty_pct`, `count` (진동 횟수 0~`CMD_VIB_COUNT_MAX`) |

### 설정 헤더 (함수 없음)
| 헤더 | 내용 | 담당 |
|---|---|---|
| `protocol.h` | 패킷 헤더 바이트, 바이트 위치, `FLAG_*` 비트, 명령 코드 (`gaitProtocol.m`과 동일하게) | C (B·C·D 합의) |
| `app_config.h` | `FOOT_ID`, `SAMPLE_PERIOD_MS`, `BT_BAUDRATE`, HC-06 설정 메모 (순수 C) | B |
| `board_config.h` | 핀·타이머·인터럽트 이름 (`VIB_GPIO_PIN`, `BT_IRQHandler` 등) | B |

## 주석
- 주석: 한국어 OK. 소스 파일은 **UTF-8 (BOM 포함)** 으로 저장 (IAR에서 한글 깨짐 방지)
  - 예외: MATLAB `.m` 파일은 **BOM 없는 UTF-8** (MATLAB 에디터 기본값. BOM을 넣으면 저장할 때마다 diff가 생김)

## Git
- `main`은 항상 빌드되는 상태 유지
- 작업은 브랜치 `feat/<내용>` → PR → B가 확인 후 merge
- `gait.ewp` 수정(새 .c 파일 추가 등)은 B에게 요청

## 제출
- 강의 규정상 최종 제출은 `main.c` 하나 (다른 .c 파일은 main.c 하단에 주석으로 첨부)
