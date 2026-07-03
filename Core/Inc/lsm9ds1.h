#ifndef LSM9DS1_H
#define LSM9DS1_H

#include "stm32wbaxx_hal.h"
#include <stdint.h>

#define LSM9DS1_WHO_AM_I_AG_OK 0x68U
#define LSM9DS1_WHO_AM_I_M_OK  0x3DU

#define LSM9DS1_AG_ADDR_LOW  0x6AU
#define LSM9DS1_AG_ADDR_HIGH 0x6BU
#define LSM9DS1_M_ADDR_LOW   0x1CU
#define LSM9DS1_M_ADDR_HIGH  0x1EU

typedef struct
{
  I2C_HandleTypeDef *hi2c;
  uint16_t ag_addr;
  uint16_t m_addr;
} LSM9DS1_Device_t;

typedef struct
{
  uint32_t timestamp_ms;

  int16_t ax_raw;
  int16_t ay_raw;
  int16_t az_raw;
  int16_t gx_raw;
  int16_t gy_raw;
  int16_t gz_raw;
  int16_t mx_raw;
  int16_t my_raw;
  int16_t mz_raw;

  int32_t ax_mg;
  int32_t ay_mg;
  int32_t az_mg;
  int32_t gx_mdps;
  int32_t gy_mdps;
  int32_t gz_mdps;
  int32_t mx_uG;
  int32_t my_uG;
  int32_t mz_uG;
} LSM9DS1_Frame_t;

void LSM9DS1_Attach(LSM9DS1_Device_t *device,
                    I2C_HandleTypeDef *hi2c,
                    uint8_t ag_addr,
                    uint8_t m_addr);
HAL_StatusTypeDef LSM9DS1_ReadWhoAmI(const LSM9DS1_Device_t *device,
                                    uint8_t *ag_id,
                                    uint8_t *m_id);
HAL_StatusTypeDef LSM9DS1_ReadRawWhoAmI(const LSM9DS1_Device_t *device,
                                       uint8_t *ag_id,
                                       uint8_t *m_id);
HAL_StatusTypeDef LSM9DS1_Init(const LSM9DS1_Device_t *device);
HAL_StatusTypeDef LSM9DS1_ReadFrame(const LSM9DS1_Device_t *device,
                                   LSM9DS1_Frame_t *frame);

#endif
