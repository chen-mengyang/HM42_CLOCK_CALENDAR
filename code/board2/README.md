# 新板 4.2 英寸黑白红屏测试记录

## 当前固件与校时

新板已从 Flash 运行带 BLE 校时的日历。双击 [打开校时.cmd](ble/打开校时.cmd)，按[校时说明](ble/README.md)操作。下方是早期的屏幕测试记录。

2027-01-01 13:04 实物刷新通过。原厂商品价签见 screen_20270101_125018.jpg，刷新中见 screen_20270101_130419.jpg，最终画面见 screen_20270101_130455.jpg。相机拍摄方向与屏幕横向相差 90 度。

## 实测配置

DA14585，Flash JEDEC A14013，容量 524288 字节。0x39000 读取 03 FF，使用默认 A 组引脚。0x3A000 配置 400×300 三色。Flash CS 为 P0_3，屏幕工作时保持高电平。

| CS | BS | RESET | SCLK | SDI | D/C | BUSY | EN |
|---|---|---|---|---|---|---|---|
| P2_1 | P1_1 低 | P0_7 | P0_0 | P0_6 | P0_5 | P2_0 高忙 | P2_3 高有效 |

panel.c 通过软复位后读 0x2F，两种内部偏置均返回 0x21。黑白平面 0x24、红色平面 0x26，刷新 0x22 + 0xC7、0x20。BUSY 持续约 38938 ms，完成标志 444F4E45，随后执行深睡与关闭屏幕供电。结果见 panel_log.txt。未确认屏幕控制器具体型号。

## 早期 RAM 屏幕复测

在工程根目录用 PowerShell 运行。使用 e² studio 附带的 SEGGER Commander 和 GNU Arm 10。实际 SRAM 在 0x07FC0000。新板已恢复 SEGGER 驱动，无需再次修改驱动。

    ./code/board2/build.ps1 panel
    ./code/board2/test.ps1
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File code/board2/camera.ps1

首次实测使用 link.ps1 分步启动、确认握手、触发刷新并读回状态。test.ps1 将这些步骤合并，尚未再次整套运行。若连接失败，在测试脚本开始尝试时给价签重新上电。刷新期间保持电源稳定。此测试仅在 RAM 运行，重新上电后由 Flash 中的固件启动。

## 新板原厂备份

只用 stock_board2/flash.bin，其他分块文件和 backup_ 开头的目录为中间数据。16 个 32 KiB 块均与单片机计算值一致，两个镜像的 CRC32 也与各自头部一致。地址 0x4000 长度 45348 校验 4AB90BAC，地址 0x1F000 长度 46688 校验 2CB46A90。SHA256 见 stock_board2/sha256.txt。使用 read.c 和 collect.ps1 完成。不要把本备份用于其他板子的整片恢复。
