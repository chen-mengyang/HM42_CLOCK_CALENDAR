# HM42 Calendar

DA14585 驱动的 4.2 英寸黑白红墨水屏日历，分辨率 400 × 300。当前固件为二维码校时版，Flash 镜像 ID 为 3。每次上电显示校时页，收到有效的 BLE 时间包后自动进入日历。平时每分钟局部刷新，跨日重绘整屏。

![开机校时界面](board2/ble/release-qr-v3/startup.png)

## 当前进度

| 项目 | 验证结果 |
| --- | --- |
| Flash 固件 | 写入第二镜像后逐字节回读通过，原厂第一镜像数据 CRC32 未改变 |
| 扫码打开网页 | 摄像头和手机可读出网址，HTTPS 页面可访问 |
| 电脑 BLE 校时 | 通过 Bleak 实机写入并核对回执，自动进入日历，分钟刷新正常 |
| 安卓 Chrome | 手机打开网页后未弹出设备列表，显示“没有选中设备”。尚未确认原因 |
| 微信小程序 | 已完成[微信测试版](https://github.com/chen-mengyang/hm_epaper_wechat)，用户反馈手机蓝牙校时成功 |

使用微信测试版时，请扫描微信开发者工具生成的预览码，点击「搜索附近的设备」，选择 `HM42-CLOCK` 校时。当前固件开机二维码仍指向校时网页。

本次提交保存了本地最新版 [校时网页](board2/ble/web/index.html)。它按设备名搜索并单独请求服务权限，区分设备选择和服务发现失败。手机报错时服务器仍运行旧版。网页模拟测试不代表手机端实测通过。

## 校时协议

设备广播名为 `HM42-CLOCK`，无需注册码。首次校时前的广播间隔为 100 ms。同步后仅在每小时的 00、10、20、30、40、50 分开始时广播约 30 秒。

| GATT 项目 | UUID | 操作 |
| --- | --- | --- |
| 服务 | `0000ff00-0000-1000-8000-00805f9b34fb` | 发现服务 |
| 时间 | `0000ff01-0000-1000-8000-00805f9b34fb` | 有响应写入，一次 12 字节 |
| 回执 | `0000ff02-0000-1000-8000-00805f9b34fb` | 写入后读取。接受时原样返回，拒绝时返回 12 个零 |

按本地时间编码。依次写入 `0x91`、年份低字节、年份高字节、月份（0–11）、日、时、分、秒、星期（日为 0）和三个零。板端自行计算星期、农历，支持 2025–2051 年。客户端应核对完整回执后再显示成功。参考 [固件处理](board2/ble/src/clock_ble.c) 和 [电脑客户端](board2/ble/test_ble.py)。

## 构建与验证

在 Windows 上使用 PowerShell 7、Python 3.12、Node.js 和 GNU Arm Embedded Toolchain 10 2021.10。脚本使用默认编译器安装路径和系统微软雅黑字体。将 Renesas DA145xx SDK 6.0.22.1401 解压到 `DA145xx_SDK/6.0.22.1401/`，该目录下应有 `sdk` 和 `projects`。从仓库根目录运行以下命令。

```powershell
git submodule update --init refs/HMCLOCK
python -m pip install Pillow zxing-cpp
python board2/ble/build.py
node board2/ble/test_web.cjs
```

固件生成在 `board2/ble/out/hm42.bin`。构建不操作开发板。HMCLOCK 子模块提供日历算法与字体，版本固定到 [0d1a576](https://github.com/tpunix/HMCLOCK/tree/0d1a576da2365b7fc1efa0d9e4174b784282152a)。首次构建会生成 `board2/calendar/hmtime.inc`。

安装 `bleak` 后可用 `python board2/ble/test_ble.py --scan` 仅扫描。去掉 `--scan` 会实际写入电脑时间。早期 RAM 月历的分钟切换测试需要 `unicorn` 和 `pyelftools`。

## 文件和硬件

- [校时与固件归档](board2/ble/README.md) 包含镜像、校验值和烧录前提。
- [接线与屏幕测试](board2/README.md) 记录测试板配置。J-Link 脚本使用本机的 `tools/renesas_link/ARM/Segger/JLink.exe`。
- [RAM 月历](board2/calendar/README.md) 包含布局、局刷波形和早期走时测试。
- [底层驱动](fw/) 包含屏幕及 SPI Flash 访问代码。早期独立调试脚本不用于部署当前 BLE 固件。

仓库不包含原厂整片备份、SDK、调试工具和抓拍照片。请单独保管本板的原厂备份。烧录脚本会校验具体板型、备份和已有镜像，不可将第二镜像文件当成整片 Flash 镜像使用。
