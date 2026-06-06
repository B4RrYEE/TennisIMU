#include "lsm9ds1.h"

#define LSM9DS1_AG_ADDR_0 (0x6AU << 1)
#define LSM9DS1_AG_ADDR_1 (0x6BU << 1)
#define LSM9DS1_M_ADDR_0  (0x1CU << 1)
#define LSM9DS1_M_ADDR_1  (0x1EU << 1)

#define WHO_AM_I      0x0FU
#define CTRL_REG1_G   0x10U
#define CTRL_REG4     0x1EU
#define CTRL_REG5_XL  0x1FU
#define CTRL_REG6_XL  0x20U
#define CTRL_REG8     0x22U
#define CTRL_REG1_M   0x20U
#define CTRL_REG2_M   0x21U
#define CTRL_REG3_M   0x22U
#define CTRL_REG4_M   0x23U

#define OUT_X_L_G     0x18U
#define OUT_X_L_XL    0x28U
#define OUT_X_L_M     0x28U

#define I2C_TIMEOUT_MS 100U

static uint16_t ag_addr = LSM9DS1_AG_ADDR_1;
static uint16_t m_addr = LSM9DS1_M_ADDR_1;

static HAL_StatusTypeDef write_reg(I2C_HandleTypeDef *hi2c, uint16_t dev, uint8_t reg, uint8_t value)
{
  return HAL_I2C_Mem_Write(hi2c, dev, reg, I2C_MEMADD_SIZE_8BIT, &value, 1U, I2C_TIMEOUT_MS);
}

static HAL_StatusTypeDef read_reg(I2C_HandleTypeDef *hi2c, uint16_t dev, uint8_t reg, uint8_t *value)
{
  return HAL_I2C_Mem_Read(hi2c, dev, reg, I2C_MEMADD_SIZE_8BIT, value, 1U, I2C_TIMEOUT_MS);
}

static HAL_StatusTypeDef read_regs(I2C_HandleTypeDef *hi2c, uint16_t dev, uint8_t reg, uint8_t *buf, uint16_t len)
{
  return HAL_I2C_Mem_Read(hi2c, dev, reg | 0x80U, I2C_MEMADD_SIZE_8BIT, buf, len, I2C_TIMEOUT_MS);
}

static int16_t le_i16(const uint8_t *p)
{
  return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static HAL_StatusTypeDef detect_addr(I2C_HandleTypeDef *hi2c,
                                     const uint16_t *candidates,
                                     uint32_t candidate_count,
                                     uint8_t expected_id,
                                     uint16_t *selected_addr,
                                     uint8_t *read_id)
{
  uint32_t idx;

  for (idx = 0U; idx < candidate_count; idx++)
  {
    uint8_t id = 0U;

    if ((read_reg(hi2c, candidates[idx], WHO_AM_I, &id) == HAL_OK) && (id == expected_id))
    {
      *selected_addr = candidates[idx];
      *read_id = id;
      return HAL_OK;
    }
  }

  return HAL_ERROR;
}

HAL_StatusTypeDef LSM9DS1_ReadWhoAmI(I2C_HandleTypeDef *hi2c, uint8_t *ag_id, uint8_t *m_id)
{
  static const uint16_t ag_candidates[] = {LSM9DS1_AG_ADDR_1, LSM9DS1_AG_ADDR_0};
  static const uint16_t m_candidates[] = {LSM9DS1_M_ADDR_1, LSM9DS1_M_ADDR_0};

  if (detect_addr(hi2c, ag_candidates, 2U, LSM9DS1_WHO_AM_I_AG_OK, &ag_addr, ag_id) != HAL_OK)
  {
    return HAL_ERROR;
  }

  return detect_addr(hi2c, m_candidates, 2U, LSM9DS1_WHO_AM_I_M_OK, &m_addr, m_id);
}

HAL_StatusTypeDef LSM9DS1_Init(I2C_HandleTypeDef *hi2c)
{
  uint8_t ag_id = 0U;
  uint8_t m_id = 0U;
  HAL_StatusTypeDef status;

  status = LSM9DS1_ReadWhoAmI(hi2c, &ag_id, &m_id);
  if (status != HAL_OK)
  {
    return status;
  }

  status = write_reg(hi2c, ag_addr, CTRL_REG8, 0x05U);
  if (status != HAL_OK)
  {
    return status;
  }
  HAL_Delay(20U);

  status = write_reg(hi2c, ag_addr, CTRL_REG8, 0x44U);
  if (status != HAL_OK)
  {
    return status;
  }

  /* Gyroscope: 119 Hz, +/-245 dps, X/Y/Z enabled. */
  status = write_reg(hi2c, ag_addr, CTRL_REG1_G, 0x60U);
  if (status != HAL_OK)
  {
    return status;
  }
  status = write_reg(hi2c, ag_addr, CTRL_REG4, 0x38U);
  if (status != HAL_OK)
  {
    return status;
  }

  /* Accelerometer: 119 Hz, +/-2 g, X/Y/Z enabled. */
  status = write_reg(hi2c, ag_addr, CTRL_REG5_XL, 0x38U);
  if (status != HAL_OK)
  {
    return status;
  }
  status = write_reg(hi2c, ag_addr, CTRL_REG6_XL, 0x60U);
  if (status != HAL_OK)
  {
    return status;
  }

  /* Magnetometer: 80 Hz, +/-4 gauss, continuous conversion. */
  status = write_reg(hi2c, m_addr, CTRL_REG1_M, 0x1CU);
  if (status != HAL_OK)
  {
    return status;
  }
  status = write_reg(hi2c, m_addr, CTRL_REG2_M, 0x00U);
  if (status != HAL_OK)
  {
    return status;
  }
  status = write_reg(hi2c, m_addr, CTRL_REG3_M, 0x00U);
  if (status != HAL_OK)
  {
    return status;
  }

  return write_reg(hi2c, m_addr, CTRL_REG4_M, 0x0CU);
}

HAL_StatusTypeDef LSM9DS1_ReadFrame(I2C_HandleTypeDef *hi2c, LSM9DS1_Frame_t *frame)
{
  uint8_t buf[6];
  HAL_StatusTypeDef status;

  frame->timestamp_ms = HAL_GetTick();

  status = read_regs(hi2c, ag_addr, OUT_X_L_XL, buf, 6U);
  if (status != HAL_OK)
  {
    return status;
  }
  frame->ax_raw = le_i16(&buf[0]);
  frame->ay_raw = le_i16(&buf[2]);
  frame->az_raw = le_i16(&buf[4]);

  status = read_regs(hi2c, ag_addr, OUT_X_L_G, buf, 6U);
  if (status != HAL_OK)
  {
    return status;
  }
  frame->gx_raw = le_i16(&buf[0]);
  frame->gy_raw = le_i16(&buf[2]);
  frame->gz_raw = le_i16(&buf[4]);

  status = read_regs(hi2c, m_addr, OUT_X_L_M, buf, 6U);
  if (status != HAL_OK)
  {
    return status;
  }
  frame->mx_raw = le_i16(&buf[0]);
  frame->my_raw = le_i16(&buf[2]);
  frame->mz_raw = le_i16(&buf[4]);

  frame->ax_mg = ((int32_t)frame->ax_raw * 61L) / 1000L;
  frame->ay_mg = ((int32_t)frame->ay_raw * 61L) / 1000L;
  frame->az_mg = ((int32_t)frame->az_raw * 61L) / 1000L;
  frame->gx_mdps = ((int32_t)frame->gx_raw * 875L) / 100L;
  frame->gy_mdps = ((int32_t)frame->gy_raw * 875L) / 100L;
  frame->gz_mdps = ((int32_t)frame->gz_raw * 875L) / 100L;
  frame->mx_uG = (int32_t)frame->mx_raw * 140L;
  frame->my_uG = (int32_t)frame->my_raw * 140L;
  frame->mz_uG = (int32_t)frame->mz_raw * 140L;

  return HAL_OK;
}
