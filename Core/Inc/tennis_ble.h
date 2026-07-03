#ifndef TENNIS_BLE_H
#define TENNIS_BLE_H

#include "stm32wbaxx_hal.h"
#include "ble_types.h"
#include <stdint.h>

#define TENNIS_BLE_DEVICE_NAME "TennisIMU"
#define TENNIS_BLE_SERVICE_UUID "0000fe40-cc7a-482a-984a-7f2ed5b3e58f"
#define TENNIS_BLE_NOTIFY_UUID  "0000fe42-8e22-4541-9d4c-21edae82ed19"
#define TENNIS_BLE_IMU_PACKET_SIZE 20U

#define TENNIS_BLE_FLAG_VALID           0x0001U
#define TENNIS_BLE_FLAG_SENSOR_UPPER_ARM 0x0002U

typedef __PACKED_STRUCT
{
  uint32_t timestamp_ms;
  uint16_t sequence;
  int16_t ax_mg;
  int16_t ay_mg;
  int16_t az_mg;
  int16_t gx_dps;
  int16_t gy_dps;
  int16_t gz_dps;
  uint16_t flags;
} TennisBleImuPacket_t;

uint8_t TennisBle_IsNotifyEnabled(void);
tBleStatus TennisBle_NotifyImu(const TennisBleImuPacket_t *packet);

#endif
