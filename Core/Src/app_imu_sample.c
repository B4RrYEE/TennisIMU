#include "app_imu_sample.h"

#include "lsm9ds1.h"
#include "main.h"
#include "tennis_ble.h"
#include <stdio.h>

#define IMU_SAMPLE_PERIOD_MS 20U
#define IMU_RETRY_PERIOD_MS  2000U
#define IMU_BLINK_PERIOD_MS  500U
#define BLE_ERROR_LOG_PERIOD_MS 1000U

extern I2C_HandleTypeDef hi2c1;

static LSM9DS1_Device_t wrist_imu;
static LSM9DS1_Device_t upper_arm_imu;
static uint8_t imus_ready = 0U;
static uint8_t wrist_ready = 0U;
static uint8_t upper_arm_ready = 0U;
static uint16_t sample_sequence = 0U;
static uint32_t last_sample_ms = 0U;
static uint32_t last_retry_ms = 0U;
static uint32_t last_blink_ms = 0U;
static uint32_t last_ble_error_ms = 0U;
static uint32_t ble_notify_failures = 0U;
static uint8_t scan_printed = 0U;

static uint8_t active_imu_count(void)
{
  return (uint8_t)((wrist_ready != 0U) + (upper_arm_ready != 0U));
}

static void update_ready_leds(uint8_t ready_count)
{
  if (ready_count == 0U)
  {
    BSP_LED_Off(LED_GREEN);
    return;
  }

  BSP_LED_On(LED_GREEN);
  if (ready_count == 2U)
  {
    BSP_LED_Off(LED_RED);
  }
  else
  {
    BSP_LED_On(LED_RED);
  }
}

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

static uint8_t try_start_one_imu(const char *name,
                                 const LSM9DS1_Device_t *device,
                                 uint8_t ag_addr,
                                 uint8_t m_addr)
{
  uint8_t ag_id = 0U;
  uint8_t m_id = 0U;

  if (LSM9DS1_ReadRawWhoAmI(device, &ag_id, &m_id) != HAL_OK)
  {
    printf("%s LSM9DS1 no I2C ACK at AG=0x%02X, M=0x%02X.\r\n",
           name, ag_addr, m_addr);
    return 0U;
  }

  printf("%s: AG[0x%02X]=0x%02X, M[0x%02X]=0x%02X\r\n",
         name, ag_addr, ag_id, m_addr, m_id);

  if ((ag_id != LSM9DS1_WHO_AM_I_AG_OK) || (m_id != LSM9DS1_WHO_AM_I_M_OK))
  {
    printf("%s LSM9DS1 unexpected WHO_AM_I, expected AG=0x%02X M=0x%02X.\r\n",
           name, LSM9DS1_WHO_AM_I_AG_OK, LSM9DS1_WHO_AM_I_M_OK);
    return 0U;
  }

  if (LSM9DS1_Init(device) != HAL_OK)
  {
    printf("%s LSM9DS1 init failed.\r\n", name);
    return 0U;
  }

  return 1U;
}

static uint8_t try_start_imus(void)
{
  uint8_t ready_count;

  if (wrist_ready == 0U)
  {
    wrist_ready = try_start_one_imu("Wrist", &wrist_imu,
                                    LSM9DS1_AG_ADDR_HIGH, LSM9DS1_M_ADDR_HIGH);
  }
  if (upper_arm_ready == 0U)
  {
    upper_arm_ready = try_start_one_imu("Upper arm", &upper_arm_imu,
                                        LSM9DS1_AG_ADDR_LOW, LSM9DS1_M_ADDR_LOW);
  }

  ready_count = active_imu_count();
  if (ready_count == 0U)
  {
    update_ready_leds(ready_count);
    if (scan_printed == 0U)
    {
      scan_printed = 1U;
      print_i2c_scan();
    }
    return 0U;
  }

  scan_printed = 0U;
  update_ready_leds(ready_count);
  if (ready_count == 2U)
  {
    printf("Both IMUs ready. BLE device name: %s\r\n", TENNIS_BLE_DEVICE_NAME);
    printf("Each sample sends wrist flags=0x0001 then upper-arm flags=0x0003.\r\n");
  }
  else
  {
    printf("Single IMU ready. Missing IMU can be connected after checking address jumpers.\r\n");
  }

  return ready_count;
}

static void frame_to_packet(const LSM9DS1_Frame_t *frame,
                            uint32_t timestamp_ms,
                            uint16_t sequence,
                            uint16_t flags,
                            TennisBleImuPacket_t *packet)
{
  packet->timestamp_ms = timestamp_ms;
  packet->sequence = sequence;
  packet->ax_mg = (int16_t)frame->ax_mg;
  packet->ay_mg = (int16_t)frame->ay_mg;
  packet->az_mg = (int16_t)frame->az_mg;
  packet->gx_dps = (int16_t)(frame->gx_mdps / 1000L);
  packet->gy_dps = (int16_t)(frame->gy_mdps / 1000L);
  packet->gz_dps = (int16_t)(frame->gz_mdps / 1000L);
  packet->flags = flags;
}

static void notify_imu_packet(const char *name,
                              const TennisBleImuPacket_t *packet,
                              uint32_t now)
{
  tBleStatus status;

  if (TennisBle_IsNotifyEnabled() == 0U)
  {
    return;
  }

  status = TennisBle_NotifyImu(packet);
  if (status != BLE_STATUS_SUCCESS)
  {
    ble_notify_failures++;
    if ((now - last_ble_error_ms) >= BLE_ERROR_LOG_PERIOD_MS)
    {
      last_ble_error_ms = now;
      printf("%s BLE notify failed: 0x%02X (total=%lu)\r\n",
             name, (unsigned int)status, (unsigned long)ble_notify_failures);
    }
  }
}

void App_ImuSample_Init(void)
{
  printf("\r\nTennis wearable IMU BLE firmware\r\n");
  printf("Dual I2C wiring: PB2=SCL, PB1=SDA, 3V3, GND\r\n");
  printf("Wrist addresses: AG=0x6B M=0x1E; upper arm: AG=0x6A M=0x1C\r\n");

  LSM9DS1_Attach(&wrist_imu, &hi2c1,
                  LSM9DS1_AG_ADDR_HIGH, LSM9DS1_M_ADDR_HIGH);
  LSM9DS1_Attach(&upper_arm_imu, &hi2c1,
                  LSM9DS1_AG_ADDR_LOW, LSM9DS1_M_ADDR_LOW);

  wrist_ready = 0U;
  upper_arm_ready = 0U;
  imus_ready = try_start_imus();
  last_retry_ms = HAL_GetTick();
}

void App_ImuSample_Process(void)
{
  uint32_t now = HAL_GetTick();

  if (imus_ready == 0U)
  {
    BSP_LED_Off(LED_GREEN);
    if ((now - last_blink_ms) >= IMU_BLINK_PERIOD_MS)
    {
      last_blink_ms = now;
      BSP_LED_Toggle(LED_RED);
    }

    if ((now - last_retry_ms) >= IMU_RETRY_PERIOD_MS)
    {
      last_retry_ms = now;
      imus_ready = try_start_imus();
    }
    return;
  }

  if ((imus_ready < 2U) && ((now - last_retry_ms) >= IMU_RETRY_PERIOD_MS))
  {
    last_retry_ms = now;
    imus_ready = try_start_imus();
  }

  if ((now - last_sample_ms) >= IMU_SAMPLE_PERIOD_MS)
  {
    LSM9DS1_Frame_t wrist_frame;
    LSM9DS1_Frame_t upper_arm_frame;
    uint16_t sequence = sample_sequence++;
    last_sample_ms = now;

    if (wrist_ready != 0U)
    {
      TennisBleImuPacket_t wrist_packet;

      if (LSM9DS1_ReadFrame(&wrist_imu, &wrist_frame) == HAL_OK)
      {
        frame_to_packet(&wrist_frame, now, sequence,
                        TENNIS_BLE_FLAG_VALID, &wrist_packet);
        notify_imu_packet("wrist", &wrist_packet, now);
      }
      else
      {
        printf("wrist IMU sample read failed\r\n");
        wrist_ready = 0U;
      }
    }

    if (upper_arm_ready != 0U)
    {
      TennisBleImuPacket_t upper_arm_packet;

      if (LSM9DS1_ReadFrame(&upper_arm_imu, &upper_arm_frame) == HAL_OK)
      {
        frame_to_packet(&upper_arm_frame, now, sequence,
                        TENNIS_BLE_FLAG_VALID | TENNIS_BLE_FLAG_SENSOR_UPPER_ARM,
                        &upper_arm_packet);
        notify_imu_packet("upper-arm", &upper_arm_packet, now);
      }
      else
      {
        printf("upper-arm IMU sample read failed\r\n");
        upper_arm_ready = 0U;
      }
    }

    imus_ready = active_imu_count();
    update_ready_leds(imus_ready);
  }
}
