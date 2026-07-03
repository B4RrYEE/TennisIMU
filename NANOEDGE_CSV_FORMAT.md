# NanoEdge Training CSV Format

Training CSV files are written in window mode by default.

In dual-sensor mode, each row is one fixed-size signal window. The default
features contain wrist channels, upper-arm channels, and component-wise
relative channels (`wrist - upper_arm`):

```text
wrist_ax0,...,upper_gz0,rel_ax0,...,rel_gz0,wrist_ax1,...
```

There is no header row by default. This is usually the safest format for
NanoEdge AI Studio signal import.

If NanoEdge AI Studio is set to `space` separator, add `--delimiter space`.
If it is set to comma separator, use the default command.

Recommended collection examples:

```powershell
python tools\ble_collect_imu.py --format window --window-size 64 --stride 64 --target-lines 100 --duration 0 --output data\forehand_train.csv
python tools\ble_collect_imu.py --format window --window-size 64 --stride 64 --target-lines 100 --duration 0 --output data\idle_train.csv
python tools\ble_collect_imu.py --format window --window-size 64 --stride 64 --target-lines 50 --duration 0 --output data\forehand_test.csv
```

Use `--features sensors` to export only the two physical sensors, or
`--features relative` to export only the six relative channels. Use
`--sensor-mode single` only with the old one-sensor firmware.

Space-separated NanoEdge example:

```powershell
python tools\ble_collect_imu.py --format window --delimiter space --window-size 64 --stride 64 --target-lines 100 --duration 0 --output data\forehand_train.csv
```

Use raw mode only for debugging:

```powershell
python tools\ble_collect_imu.py --format raw --duration 10 --output data\debug_raw.csv
```

At the current 50 Hz sample rate:

- `--window-size 64` is about 1.28 seconds per row.
- `--window-size 128` is about 2.56 seconds per row.
- `--target-lines 100` gives 100 training examples, not one oversized row.
