# TennisIMU

基于 STM32WBA55 和 LSM9DS1 的网球动作采集项目。固件以约 50 Hz
读取加速度计、陀螺仪数据，并通过 BLE 通知发送到电脑；Python 工具负责接收
数据并导出为 NanoEdge AI Studio 可用的 CSV。

## 功能

- STM32WBA55CG 驱动 LSM9DS1 九轴传感器
- 通过 I2C 自动检测 LSM9DS1 地址
- 以 20 ms 周期采集三轴加速度和三轴角速度
- 自定义 BLE 服务实时发送 20 字节 IMU 数据包
- Python 脚本按原始采样或固定窗口格式保存 CSV
- 支持直接生成 NanoEdge AI Studio 训练数据

## 硬件与软件

硬件：

- NUCLEO-WBA55CG 开发板
- LSM9DS1 九轴传感器模块
- USB 数据线和杜邦线

软件：

- STM32CubeIDE
- STM32Cube FW_WBA V1.7.0
- Python 3.9 或更高版本
- 支持 BLE 的 Windows、Linux 或 macOS 电脑

## 硬件接线

| LSM9DS1 | NUCLEO-WBA55CG | 说明 |
|---|---|---|
| VIN / 3V3 | 3V3 | 电源 |
| GND | GND | 地 |
| SCL | PB2 | I2C1 时钟 |
| SDA | PB1 | I2C1 数据 |

传感器模块必须使用 3.3 V 逻辑电平。如果模块没有板载 I2C 上拉电阻，需要为
SCL 和 SDA 增加合适的上拉电阻。

## 编译与烧录

1. 使用 STM32CubeIDE，选择 `File > Import`。
2. 选择 `Existing Projects into Workspace`。
3. 选择本仓库根目录并导入项目 `111`。
4. 确认已安装 STM32Cube FW_WBA V1.7.0。
5. 连接 NUCLEO-WBA55CG，执行 `Build Project`。
6. 点击 `Run` 或 `Debug`，通过板载 ST-LINK 烧录固件。

也可以用 STM32CubeMX 打开 `111.ioc` 查看或修改外设配置。重新生成代码前请先
提交当前修改，并检查 CubeMX 是否保留了用户代码。

固件启动后：

- 绿色 LED 常亮表示 LSM9DS1 初始化成功。
- 红色 LED 闪烁表示未检测到传感器，固件每 2 秒重试一次。
- 串口参数为 `115200 8N1`，可查看 I2C 扫描和 BLE 初始化日志。
- BLE 广播名称为 `TennisIMU`。

## Python 环境

在仓库根目录打开 PowerShell：

```powershell
python -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -r tools\requirements.txt
```

Linux 或 macOS 激活环境时使用：

```bash
source .venv/bin/activate
```

## 采集数据

先给开发板上电并确认 `TennisIMU` 正在广播，然后运行：

```powershell
python tools\ble_collect_imu.py --format raw --duration 10 --output data\debug_raw.csv
```

该命令采集 10 秒原始数据，每个 BLE 通知对应 CSV 中的一行。

生成 NanoEdge AI Studio 训练窗口：

```powershell
python tools\ble_collect_imu.py --format window --window-size 64 --stride 64 --target-lines 100 --duration 0 --output data\forehand_train.csv
```

当前采样率约为 50 Hz，因此 64 个采样点约对应 1.28 秒。采集其他动作时只需
修改输出文件名，例如：

```powershell
python tools\ble_collect_imu.py --format window --window-size 64 --stride 64 --target-lines 100 --duration 0 --output data\idle_train.csv
```

常用参数：

| 参数 | 作用 |
|---|---|
| `--format raw` | 每个采样保存一行，适合调试 |
| `--format window` | 每个固定长度窗口保存一行，适合训练 |
| `--window-size 64` | 每个窗口包含 64 个采样 |
| `--stride 64` | 每生成一行向前移动 64 个采样 |
| `--target-lines 100` | 保存 100 个窗口后停止 |
| `--duration 0` | 不限制采集时间 |
| `--axes accel` | 只导出三轴加速度 |
| `--axes gyro` | 只导出三轴角速度 |
| `--delimiter space` | 使用空格分隔数据 |
| `--address ADDRESS` | 跳过名称扫描，直接连接指定 BLE 地址 |

完整命令说明：

```powershell
python tools\ble_collect_imu.py --help
```

## BLE 协议

- 设备名称：`TennisIMU`
- 服务 UUID：`0000fe40-cc7a-482a-984a-7f2ed5b3e58f`
- Notify UUID：`0000fe42-8e22-4541-9d4c-21edae82ed19`
- 通知长度：20 字节，小端序

详细字段定义见 [BLE_IMU_PROTOCOL.md](BLE_IMU_PROTOCOL.md)，NanoEdge CSV 格式见
[NANOEDGE_CSV_FORMAT.md](NANOEDGE_CSV_FORMAT.md)。

## 项目结构

```text
.
|-- Core/                     STM32 应用代码和头文件
|-- Drivers/                  STM32 HAL、CMSIS 和开发板支持包
|-- tools/
|   |-- ble_collect_imu.py    BLE 数据采集与 CSV 导出工具
|   `-- requirements.txt      Python 依赖
|-- 111.ioc                   STM32CubeMX 工程配置
|-- BLE_IMU_PROTOCOL.md       BLE 数据包协议
`-- NANOEDGE_CSV_FORMAT.md    NanoEdge 数据格式说明
```

`data/` 用于存放本地采集数据，CSV 默认不会提交到 Git。

## 常见问题

找不到 `TennisIMU`：

- 确认开发板已烧录并正常运行。
- 关闭可能已连接该设备的手机应用或其他采集程序。
- 确认电脑蓝牙已开启，并尝试增大 `--scan-timeout`。

提示未检测到 LSM9DS1：

- 检查 3.3 V、GND、PB2/SCL 和 PB1/SDA 接线。
- 查看 115200 波特率串口日志中的 I2C 扫描结果。
- 固件支持常见的加速度计/陀螺仪地址 `0x6A`、`0x6B` 和磁力计地址
  `0x1C`、`0x1E`。

Python 提示缺少 `bleak`：

```powershell
python -m pip install -r tools\requirements.txt
```
