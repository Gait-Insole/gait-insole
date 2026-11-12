/**
 * app.h - 전체 흐름(상태 머신 + 50Hz 반복)을 담당하는 모듈
 * 담당: B
 */
#ifndef APP_H
#define APP_H

void app_init(void);   /* 모든 모듈을 초기화. main()에서 처음에 한 번 호출 */
void app_loop(void);   /* main()의 while(1) 안에서 계속 호출 */

#endif /* APP_H */
