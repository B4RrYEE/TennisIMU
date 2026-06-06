#include "app_imu_sample.h"

#include "lsm9ds1.h"
#include "main.h"
#include "tennis_ble.h"
#include <stdio.h>

#define IMU_SAMPLE_PERIOD_MS 20U
#define IMU_RETRY_PERIOD_MS  2000U
#define IMU_BLINK_PERIOD_MS  500U

extern I2C_HandleTypeDef hi2c1;

static uint8_t imu_ready = 0U;
static uint16_t sample_sequence = 0U;
static uint32_t last_sample_ms = 0U;
static uint32_t last_retry_ms = 0U;
static uint32_t last_blink_ms = 0U;
static uint8_t scan_printed = 0U;

static void print_i2c_scan(void)
{
  uint8_t found = 0U;
  uint8_t addr;

  printf("I2C scan:");
  for (addr = 1U; addr < 0x7FU; addr++)
  {
    if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(addr << 1), 2U, 5U) == HAL_OK)
    {
      printf(" 0x%02X", addr);
      found = 1U;
    }
  }

  if (found == 0U)
  {
    printf(" none");
  }
  printf("\r\n");
}

static uint8_t try_start_imu(void)
{
  uint8_t ag_id = 0U;
  uint8_t m_id = 0U;

  if (LSM9DS1_ReadWhoAmI(&hi2c1, &ag_id, &m_id) != HAL_OK)
  {
    printf("LSM9DS1 not detected. Expected AG=0x68, M=0x3D.\r\n");
    if (scan_printed == 0U)
    {
      scan_printed = 1U;
      print_i2c_scan();
    }
    return 0U;
  }

  printf("AG WHO_AM_I=0x%02X, M WHO_AM_I=0x%02X\r\n", ag_id, m_id);

  if (LSM9DS1_Init(&hi2c1) != HAL_OK)
  {
    printf("LSM9DS1 init failed.\r\n");
    return 0U;
  }

  BSP_LED_Off(LED_RED);
  BSP_LED_On(LED_GREEN);
  printf("IMU ready. BLE device name: %s\r\n", TENNIS_BLE_DEVICE_NAME);
  printf("BLE packet: t_ms,seq,ax_mg,ay_mg,az_mg,gx_dps,gy_dps,gz_dps,flags\r\n");

  return 1U;
}

void App_ImuSample_Init(void)
{
  printf("\r\nTennis wearable IMU BLE firmware\r\n");
  printf("Wiring: PB2=SCL, PB1=SDA, 3V3, GND\r\n");

  imu_ready = try_start_imu();
  last_retry_ms = HAL_GetTick();
}

void App_ImuSample_Process(void)
{
  uint32_t now = HAL_GetTick();

  if (imu_ready == 0U)
  {
    if ((now - last_blink_ms) >= IMU_BLINK_PERIOD_MS)
    {
      last_blink_ms = now;
      BSP_LED_Toggle(LED_RED);
    }

    if ((now - last_retry_ms) >= IMU_RETRY_PERIOD_MS)
    {
      last_retry_ms = now;
      imu_ready = try_start_imu();
    }
    return;
  }

  if ((now - last_sample_ms) >= IMU_SAMPLE_PERIOD_MS)
  {
    LSM9DS1_Frame_t frame;
    last_sample_ms = now;

    if (LSM9DS1_ReadFrame(&hi2c1, &frame) == HAL_OK)
    {
      TennisBleImuPacket_t packet;

      packet.timestamp_ms = frame.timestamp_ms;
      packet.sequence = sample_sequence++;
      packet.ax_mg = (int16_t)frame.ax_mg;
      packet.ay_mg = (int16_t)frame.ay_mg;
      packet.az_mg = (int16_t)frame.az_mg;
      packet.gx_dps = (int16_t)(frame.gx_mdps / 1000L);
      packet.gy_dps = (int16_t)(frame.gy_mdps / 1000L);
      packet.gz_dps = (int16_t)(frame.gz_mdps / 1000L);
      packet.flags = 0x0001U;

      (void)TennisBle_NotifyImu(&packet);
    }
    else
    {
      printf("sample read failed\r\n");
      imu_ready = 0U;
      BSP_LED_Off(LED_GREEN);
      BSP_LED_On(LED_RED);
    }
  }
}
