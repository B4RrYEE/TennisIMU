# TennisIMU BLE IMU Protocol

Device name: `TennisIMU`

Notify characteristic UUID:

`0000fe42-8e22-4541-9d4c-21edae82ed19`

Each notification is 20 bytes, little endian. Each 50 Hz sample consists of
two notifications with the same `timestamp_ms` and `sequence`: wrist first,
then upper arm.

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

Flags:

- Bit 0 (`0x0001`): sample valid.
- Bit 1 (`0x0002`): sensor location; 0 is wrist, 1 is upper arm.

Therefore, a wrist packet has flags `0x0001` and its matching upper-arm packet
has flags `0x0003`.

The normal dual-sensor stream contains both packets for each sequence number. If
only one sensor is online, the firmware may send only that sensor's packet while
it continues retrying the missing IMU; paired CSV export should wait until both
packets are present.

Current sampling period is 20 ms, about 50 paired samples per second.
