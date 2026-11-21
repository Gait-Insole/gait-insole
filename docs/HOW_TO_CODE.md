# 코드 작성 가이드 (팀원용)

> 처음 한 번은 끝까지 읽어주세요. 10분이면 됩니다.
> 이름 규칙과 **헤더별 함수 목록**은 `docs/CONVENTIONS.md`, 전체 일정은 `docs/project-plan.md`에 있어요.

---

## 1. 큰 그림: 코드가 어떻게 생겼나

`main.c`에는 거의 아무것도 없어요. 실제 코드는 전부 `firmware/App/` 안에 **기능별 파일**로 나뉘어 있습니다.

```
main.c ── app_init() / app_loop()  만 호출
             │
           app.c  (B)  ← 50Hz 타이머, 상태 머신, 아래 모듈을 순서대로 호출
             │
   ┌────────┬┴───────┬─────────┬──────────┬──────────┐
 fsr.c    vib.c   button.c    bt.c     packet.c    gait.c
 (B)      (B)      (B)        (C)       (C)         (C)
 ADC      PWM      EXTI       USART     패킷 생성    착지 판정
                                         /파싱
```

20ms마다 일어나는 일 (`app.c`의 `run_one_tick()`):

```
fsr_read() → gait_update() → 이상하면 vib_pulse() → packet_build_data() → bt_send()
```

PC에서 진동 명령이 오면: `bt_read_byte()` → `packet_parse_byte()` → `vib_pattern()` (받은 횟수만큼 진동)

**식당 비유**: `app.c`는 홀 매니저예요. 직접 요리는 안 하고 "주문 받아(fsr) → 요리해(gait) → 서빙해(bt)" 순서만 지시합니다. 각 모듈은 자기 요리만 잘하면 돼요. 그래서 다른 사람 파일을 열어볼 필요가 거의 없습니다.

---

## 2. 내 파일은 어디?

| 역할 | 내가 수정하는 파일 | 채울 함수 |
|---|---|---|
| **A. 하드웨어** | `docs/` (회로도, 측정표), `data/` (측정값 CSV) | 코드 없음. 저항값·센서 좌표를 B·D에게 전달 |
| **B. 펌웨어 코어** | `App/app.c`, `fsr.c`, `vib.c`, `button.c`, `board_config.h`, `app_config.h` | `fsr_init/read/calibrate_zero`, `vib_init/pulse/pattern/stop`, `button_init`, `tick_timer_init` + 각 IRQ 핸들러 |
| **C. 통신·알고리즘** | `App/bt.c`, `packet.c`, `gait.c`, `protocol.h` | `bt_init/send` + USART IRQ, `packet_build_data/parse_byte`, `gait_update` |
| **D. PC 시각화** | `pc_visualizer/` 전체 | MATLAB 화면 (`GaitVisualizer.m`) |

- `.h` 파일 = **약속(계약서)**. 함수 이름·인자를 바꾸려면 그 함수를 쓰는 사람과 먼저 합의하세요.
- `.c` 파일 = **내 구현**. 안쪽은 마음대로 바꿔도 됩니다.
- 할 일은 코드에 `TODO(B)`, `TODO(C)`처럼 표시돼 있어요. IAR에서 `Edit > Find and Replace > Find in Files`로 `TODO(내역할)`을 검색하면 할 일이 전부 나옵니다.

---

## 3. 코드 작성 규칙 5가지

1. **다른 사람 `.c` 파일은 수정하지 않기.** 필요한 게 있으면 그 사람에게 요청하세요.
   `main.c`, `lib/`, `system_stm32f4xx.c`, `stm32f4xx_it.c`도 건드리지 않아요.
2. **전역 변수는 파일 안에서만 쓰기** (`static`). 다른 파일의 값이 필요하면 함수로 받아오세요.
3. **인터럽트 핸들러(IRQHandler)는 짧게.** 플래그만 세우고 끝냅니다. 실제 처리는 `app_loop()`에서 해요.
   ```c
   void EXTI15_10_IRQHandler(void)
   {
       EXTI_ClearITPendingBit(EXTI_Line13);
       s_pressed = 1;          // just set a flag
   }
   ```
4. **`gait.c`, `packet.c`에는 `stm32f4xx.h`를 include하지 않기.** 그래야 보드 없이 PC에서 테스트할 수 있어요.
5. **핀·타이머 이름은 `board_config.h`에 정의된 것만 쓰기.** 코드에 `GPIO_Pin_6`, `TIM4`를 직접 쓰지 말고 `VIB_GPIO_PIN`, `VIB_TIM`처럼 쓰세요. 핀을 바꿀 땐 `board_config.h`만 고치면 됩니다.
   - 하드웨어와 상관없는 설정(`FOOT_ID`, `SAMPLE_PERIOD_MS`, `BT_BAUDRATE`)은 `app_config.h`에 있어요. `gait.c`, `packet.c`는 이쪽만 include 합니다.

IRQ 핸들러도 `board_config.h`의 이름을 써요. 예를 들어 `button.c`의 `BTN_IRQHandler`는 컴파일될 때 `EXTI15_10_IRQHandler`로 바뀝니다. 그래서 **`stm32f4xx_it.c`에 같은 핸들러를 또 쓰면 안 돼요** (이름이 겹쳐서 링크 에러).

---

## 4. Git 작업 순서 (GitHub Desktop 기준)

### 처음 한 번만
1. GitHub 초대 메일 수락
2. GitHub Desktop → `File > Clone repository` → `gait-insole` 선택
   - 저장 위치: **한글·공백 없는 짧은 경로** (예: `C:\gait-insole`), 바탕화면·OneDrive 폴더 X
3. IAR로 `firmware/gait.eww` 열기 → `Make` → 에러 없으면 준비 완료

### 작업할 때마다
```
① Pull  →  ② 브랜치 만들기  →  ③ 코딩·빌드  →  ④ Commit  →  ⑤ Push  →  ⑥ Pull Request
```

| 단계 | GitHub Desktop에서 | 설명 |
|---|---|---|
| ① | `Current branch: main` 상태에서 `Fetch origin` → `Pull` | 최신 코드 받기 |
| ② | `Current branch` → `New branch` → 이름 `feat/fsr-adc` | 내 작업 공간 만들기 |
| ③ | IAR에서 코딩, **빌드 성공 확인** | 빌드 안 되는 코드는 올리지 않기 |
| ④ | 왼쪽 아래 Summary에 `fsr: add ADC scan with DMA` → `Commit` | 작게 자주 커밋 |
| ⑤ | `Push origin` | GitHub에 올리기 |
| ⑥ | `Create Pull Request` → 웹에서 `Create` | B가 확인 후 main에 합침 |

**브랜치 비유**: `main`은 팀 공용 최종본, 브랜치는 내 연습장이에요. 연습장에서 다 되면 PR로 "최종본에 넣어줘"라고 요청하는 거예요.

### 주의
- IAR에서 옵션을 실수로 바꿨다면 GitHub Desktop에서 `gait.ewp` 우클릭 → `Discard changes`로 되돌리세요.
- 충돌(conflict)이 나면 혼자 해결하려고 하지 말고 B에게 연락하세요.

---

## 5. 혼자 테스트하는 법

- **B**: 모듈 하나씩. 예) `vib_pulse(50, 1000)`만 호출해서 1초 진동하는지 확인
- **C**: `gait.c`, `packet.c`는 PC의 gcc로도 컴파일됩니다. `data/`의 CSV를 읽어서 `gait_update()`에 넣어보는 작은 테스트 프로그램을 만들어 쓰세요. HC-06은 PC 터미널 프로그램으로 문자열 송수신부터 확인하세요.
- **D**: 보드가 없어도 `GaitVisualizer`의 "가짜 데이터" 모드로 화면을 테스트할 수 있어요. 함수 단위 테스트는 `pc_visualizer/`에서 `runtests('tests')`.
  ```matlab
  pkt = buildDataPacket('L', 0, 0, 100, 200, 300, 0);   % 가짜 패킷 1개
  p = parsePacketStream(pkt)
  ```

---

## 6. 제출할 때

강의 규정상 최종 제출은 **`main.c` 하나**예요 (다른 파일은 main.c 하단에 주석으로 첨부). 손으로 복붙하지 말고 저장소 루트에서 이렇게 실행하세요.

```
python tools/merge_for_submit.py
```

→ `firmware/submit/main.c`가 생성됩니다. 이 파일을 팀 대표가 업로드하면 돼요.

---

## 7. 막히면

| 상황 | 할 일 |
|---|---|
| 빌드 에러 | 에러 메시지 전체를 단톡방에 공유 |
| 함수 인자를 바꾸고 싶음 | `.h` 수정 전에 그 함수를 쓰는 사람과 합의 |
| 패킷 형식을 바꾸고 싶음 | B·C·D 합의 후 `protocol.h`와 `gaitProtocol.m`을 **같이** 수정 |
