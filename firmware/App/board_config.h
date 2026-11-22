/**
 * board_config.h - 핀, 타이머, 인터럽트 등 하드웨어 설정을 한 곳에 모아둔 파일
 * 담당: B
 * 상태: 임시안 - 11/14까지 실제 보드 기준으로 B가 확정할 것
 *
 * 규칙: 다른 .c 파일에서 GPIO_Pin_6, TIM4 같은 값을 직접 쓰지 말고
 *       여기 있는 이름(VIB_GPIO_PIN, VIB_TIM ...)만 쓸 것.
 *       -> 핀을 바꿀 때 이 파일만 고치면 전체에 반영됨.
 *
 * 하드웨어와 상관없는 설정(FOOT_ID, 주기, 통신 속도)은 app_config.h 에 있음.
 *
 * 타이머 사용 현황 (겹치면 안 됨)
 *   TIM2 : 20ms 주기 인터럽트 (app.c)  <- lec7 실습의 TIM2 설정과 같은 방식
 *   TIM4 : 진동 모터 PWM (vib.c)        <- lec7 PWM 실습과 같은 핀/타이머
 *
 * 쓰면 안 되는 핀
 *   PA2/PA3   : ST-Link USB 시리얼 (디버깅용으로 비워둠)
 *   PA5       : 보드 LED(LD2)
 *   PA13/PA14 : 디버거(SWD) 연결선. 건드리면 보드에 굽기/디버깅이 안 될 수 있음
 */
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "stm32f4xx.h"
#include "app_config.h"

/* ================= FSR 압력 센서 3개 (fsr.c) =================
 * 뒤꿈치 PA0 (ADC1 채널 0), 엄지 쪽 PA1 (채널 1), 새끼 쪽 PA4 (채널 4) */
#define FSR_GPIO_PORT       GPIOA
#define FSR_GPIO_CLK        RCC_AHB1Periph_GPIOA
#define FSR_GPIO_PINS       (GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_4)

#define FSR_ADC             ADC1
#define FSR_ADC_CLK         RCC_APB2Periph_ADC1
#define FSR_CH_HEEL         ADC_Channel_0
#define FSR_CH_INNER        ADC_Channel_1
#define FSR_CH_OUTER        ADC_Channel_4

/* ADC1 -> 메모리 자동 복사용 DMA (ADC1은 DMA2 Stream0 Channel0에 연결됨) */
#define FSR_DMA_CLK         RCC_AHB1Periph_DMA2
#define FSR_DMA_STREAM      DMA2_Stream0
#define FSR_DMA_CHANNEL     DMA_Channel_0

/* ================= 진동 모터 (vib.c) =================
 * PB6, TIM4 채널 1 */
#define VIB_GPIO_PORT       GPIOB
#define VIB_GPIO_CLK        RCC_AHB1Periph_GPIOB
#define VIB_GPIO_PIN        GPIO_Pin_6
#define VIB_GPIO_PINSRC     GPIO_PinSource6
#define VIB_GPIO_AF         GPIO_AF_TIM4
#define VIB_TIM             TIM4
#define VIB_TIM_CLK         RCC_APB1Periph_TIM4    /* TIM4는 APB1 버스 */
/* 진동 1회 길이·간격(VIB_ON_MS / VIB_OFF_MS)은 app_config.h 에 있음 */
#define VIB_PWM_Prescaler   27
#define VIB_PWM_PERIOD      1000

/* ================= 버튼 (button.c) =================
 * PC13 (보드에 달린 파란 USER 버튼), EXTI13 */
#define BTN_GPIO_PORT       GPIOC
#define BTN_GPIO_CLK        RCC_AHB1Periph_GPIOC
#define BTN_GPIO_PIN        GPIO_Pin_13
#define BTN_EXTI_PORTSRC    EXTI_PortSourceGPIOC
#define BTN_EXTI_PINSRC     EXTI_PinSource13
#define BTN_EXTI_LINE       EXTI_Line13
#define BTN_IRQn            EXTI15_10_IRQn         /* 10~15번 핀은 인터럽트를 같이 씀 */
#define BTN_IRQHandler      EXTI15_10_IRQHandler

/* ================= HC-06 블루투스 (bt.c) =================
 * PA9 = 보드 TX -> HC-06 RXD,  PA10 = 보드 RX <- HC-06 TXD  (USART1) */
#define BT_GPIO_PORT        GPIOA
#define BT_GPIO_CLK         RCC_AHB1Periph_GPIOA
#define BT_TX_PIN           GPIO_Pin_9
#define BT_RX_PIN           GPIO_Pin_10
#define BT_TX_PINSRC        GPIO_PinSource9
#define BT_RX_PINSRC        GPIO_PinSource10
#define BT_GPIO_AF          GPIO_AF_USART1
#define BT_USART            USART1
#define BT_USART_CLK        RCC_APB2Periph_USART1  /* USART1은 APB2 버스 */
#define BT_IRQn             USART1_IRQn
#define BT_IRQHandler       USART1_IRQHandler

/* ================= 20ms 주기 타이머 (app.c) ================= */
#define TICK_TIM            TIM2
#define TICK_TIM_CLK        RCC_APB1Periph_TIM2
#define TICK_IRQn           TIM2_IRQn
#define TICK_IRQHandler     TIM2_IRQHandler
#define SAMPLE_PRESCALER_MS 16000   /* TIM2 클럭 16MHz(HSI, PLL 미사용) / 16000 = 1kHz -> 1틱 = 1ms */
/* 주기 SAMPLE_PERIOD_MS(20ms)는 app_config.h 에 있음 (이 파일 위에서 include) */
#endif /* BOARD_CONFIG_H */
