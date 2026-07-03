# TennisIMU

基于 STM32WBA55 和双 LSM9DS1 的网球动作采集项目。手腕和大臂传感器以约
50 Hz 同步读取加速度计、陀螺仪数据，并通过 BLE 通知发送到电脑；Python
工具负责配对数据并导出为 NanoEdge AI Studio 可用的 CSV。

## 功能

- STM32WBA55CG 在同一 I2C 总线上驱动两个 LSM9DS1
- 使用不同的 AG、M 地址区分手腕和大臂传感器
- 以 20 ms 周期同步采集两组六轴运动数据
- 自定义 BLE 服务按相同序号发送两个 20 字节 IMU 数据包
- Python 脚本按原始采样或固定窗口格式保存 CSV
- 支持生成双传感器及手腕减大臂的相对运动特征

## 硬件与软件

硬件：

- NUCLEO-WBA55CG 开发板
- LSM9DS1 九轴传感器模块两个
- USB 数据线和杜邦线

软件：

- STM32CubeIDE
- STM32Cube FW_WBA V1.7.0
- Python 3.9 或更高版本
- 支持 BLE 的 Windows、Linux 或 macOS 电脑

## 硬件接线

| 信号 | 手腕 LSM9DS1 | 大臂 LSM9DS1 | NUCLEO-WBA55CG |
|---|---|---|---|
| 电源 | VIN / 3V3 | VIN / 3V3 | 3V3 |
| 地 | GND | GND | GND |
| I2C 时钟 | SCL | SCL | PB2 / I2C1_SCL |
| I2C 数据 | SDA | SDA | PB1 / I2C1_SDA |
| AG 地址选择 | SDO_AG 接 3V3 | SDO_AG 接 GND | - |
| M 地址选择 | SDO_M 接 3V3 | SDO_M 接 GND | - |
| 接口选择 | CS_AG、CS_M 接 3V3 | CS_AG、CS_M 接 3V3 | - |

手腕模块地址为 `AG=0x6B、M=0x1E`，大臂模块地址为
`AG=0x6A、M=0x1C`。部分模块将地址选择脚标为 `SDOG/SDOXM`。

传感器模块必须使用 3.3 V 逻辑电平。若大臂模块的地址脚通过焊桥默认上拉，
应先断开对应上拉焊桥，再将地址脚接地，不能直接把上拉电源短接到 GND。
两块模块共用一组 I2C 上拉即可；若没有板载上拉，可在主板端为 SCL、SDA
各加一个 2.2 kΩ 至 4.7 kΩ 的 3.3 V 上拉电阻。

安装时应标记两块模块的 X/Y/Z 方向，并保证每次佩戴方向一致。建议在准备姿势下
让两块模块同名轴大致同向，否则分量相减得到的相对特征会混入安装方向误差。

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

- 绿色 LED 常亮且红色 LED 熄灭表示两颗 LSM9DS1 均初始化成功。
- 绿色 LED 和红色 LED 同时常亮表示当前只有一颗传感器可用，固件每 2 秒重试另一颗。
- 红色 LED 闪烁且绿色 LED 熄灭表示未检测到可用传感器，固件每 2 秒重试一次。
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

该命令采集 10 秒原始数据；正常双传感器状态下，手腕和大臂两个 BLE 通知配对后，
对应 CSV 中的一行。如果只有一颗传感器在线，默认双传感器模式会等待配对包，
不会生成完整训练行。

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
| `--features sensors` | 只导出手腕和大臂的 12 个物理通道 |
| `--features relative` | 只导出手腕减大臂的 6 个相对通道 |
| `--features both` | 导出 12 个物理通道和 6 个相对通道，默认值 |
| `--sensor-mode single` | 兼容旧版单传感器固件 |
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
- 通知长度：20 字节，小端序；每个采样点包含同序号的手腕、大臂通知各一个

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

- 检查 3.3 V、GND、PB2/SCL、PB1/SDA 和四个地址选择脚。
- 查看 115200 波特率串口日志中的 I2C 扫描结果。
- 正确接线时 I2C 扫描应同时看到 `0x1C`、`0x1E`、`0x6A`、`0x6B`。

Python 提示缺少 `bleak`：

```powershell
python -m pip install -r tools\requirements.txt
```
