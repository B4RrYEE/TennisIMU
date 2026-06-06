# TennisIMU BLE IMU Protocol

Device name: `TennisIMU`

Notify characteristic UUID:

`0000fe42-8e22-4541-9d4c-21edae82ed19`

Each notification is 20 bytes, little endian:

| Offset | Type | Name | Unit |
|---:|---|---|---|
| 0 | uint32 | timestamp_ms | ms |
| 4 | uint16 | sequence | sample counter |
| 6 | int16 | ax_mg | mg |
| 8 | int16 | ay_mg | mg |
| 10 | int16 | az_mg | mg |
| 12 | int16 | gx_dps | deg/s |
| 14 | int16 | gy_dps | deg/s |
| 16 | int16 | gz_dps | deg/s |
| 18 | uint16 | flags | bit flags |

Current sampling period is 20 ms, about 50 Hz.
