#ifndef STM32_LPM_IF_H
#define STM32_LPM_IF_H

#ifdef __cplusplus
extern "C" {
#endif

void PWR_EnterSleepMode(void);
void PWR_ExitSleepMode(void);
void PWR_EnterStopMode(void);
void PWR_ExitStopMode(void);
void PWR_EnterOffMode(void);
void PWR_ExitOffMode(void);
void PWR_EnableSleepMode(void);
void PWR_DisableSleepMode(void);

#ifdef __cplusplus
}
#endif

#endif /* STM32_LPM_IF_H */
