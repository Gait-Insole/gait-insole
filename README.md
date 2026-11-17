# gait-insole

보행 분석 스마트 깔창 (NUCLEO-F411RE x2 + PC Visualizer)

## 폴더 구조
- `firmware/` : IAR EWARM 프로젝트 (`gait.eww`를 열면 됨)
  - `App/` : 우리가 작성하는 모듈 (fsr, vib, button, bt, packet, gait, app)
  - `lib/` : StdPeriph V1.9.0 + CMSIS 복사본 (수정 금지)
- `pc_visualizer/` : MATLAB R2026b (uifigure)
- `docs/` : 문서 (`HOW_TO_CODE.md` 작업 방법, `CONVENTIONS.md` 코드 규칙·함수 목록, `project-plan.md` 일정·역할)
- `data/` : 보행 녹화 데이터 (CSV)
- `tools/` : 제출용 main.c 합치기 스크립트

## 시작하기
1. 저장소를 clone (경로에 한글/공백 X, OneDrive 폴더 X)
2. IAR에서 `firmware/gait.eww` 열기 → Make → 에러 없이 빌드되면 OK

## 규칙
- **처음이면 `docs/HOW_TO_CODE.md`부터 읽기**
- `docs/CONVENTIONS.md` 참고
- `gait.ewp`(파일 추가/옵션 변경)는 통합 담당(B)만 수정
