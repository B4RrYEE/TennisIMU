/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32wbaxx_hal.h"
#include "app_conf.h"
#include "app_entry.h"
#include "app_common.h"

#include "stm32wbaxx_ll_bus.h"
#include "stm32wbaxx_ll_cortex.h"
#include "stm32wbaxx_ll_dma.h"
#include "stm32wbaxx_ll_exti.h"
#include "stm32wbaxx_ll_gpio.h"
#include "stm32wbaxx_ll_icache.h"
#include "stm32wbaxx_ll_pwr.h"
#include "stm32wbaxx_ll_rcc.h"
#include "stm32wbaxx_ll_system.h"
#include "stm32wbaxx_ll_utils.h"

#include "stm32wbaxx_nucleo.h"
#include <stdio.h>

void Error_Handler(void);
void MX_GPIO_Init(void);
void MX_RTC_Init(void);
void MX_ICACHE_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
