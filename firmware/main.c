/**
 * main.c - 프로그램 시작점 (입구 역할만 함)
 *
 * 실제 기능은 전부 App/ 폴더 안에 있음. 이 파일은 수정할 필요 없음.
 * 클럭 설정(SystemInit)은 main()보다 먼저 startup 파일이 자동으로 호출함.
 */
#include "app.h"

int main(void)
{
    app_init();        /* 모든 모듈 초기화 (ADC, PWM, 버튼, 블루투스, 타이머) */
    while (1) {
        app_loop();    /* 무한 반복: 버튼 확인, PC 명령 확인, 20ms마다 측정/송신 */
    }
}
