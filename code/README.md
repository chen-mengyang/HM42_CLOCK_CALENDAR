# HM42 固件与驱动

首次编译请从[仓库根目录](../README.md#构建与验证)执行构建命令。SDK 解压到仓库根目录的 `DA145xx_SDK/`，调试工具放在根目录的 `tools/`。

| 路径 | 用途 |
| --- | --- |
| [board2/ble](board2/ble/) | 日历和相册固件、蓝牙协议、开机码生成及自动化测试 |
| [board2](board2/) | 主控接线、屏幕测试和原厂备份工具 |
| [board2/calendar](board2/calendar/) | RAM 版月历、局刷实验和日历数据生成 |
| [fw](fw/) | 墨水屏、SPI Flash 和主控底层驱动 |
| [refs/HMCLOCK](https://github.com/tpunix/HMCLOCK/tree/0d1a576da2365b7fc1efa0d9e4174b784282152a) | 固定版本的日历算法和字库，通过 Git 子模块获取 |

制作后置 Type-C 外壳时，请查看 [V2 打印件、STEP 模型和装配尺寸](../enclosure/)。
