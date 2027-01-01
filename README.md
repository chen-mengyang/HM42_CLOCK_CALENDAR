# HM42 Calendar

4.2 英寸 400 × 300 黑白红墨水屏，主控 DA14585。V9 提供整屏月历和全屏电子相册两种模式。月历顶部同一行显示年月、干支、生肖、周数和主控供电电压。每格用大字显示公历日期，下方标注农历、节日或节气。日历跨日全刷，无分钟局刷。相册保留一张完整画面，直至用户发送新内容或设备重新上电。

## 项目目录

| 目录 | 内容 | 从这里开始 |
| --- | --- | --- |
| [code · 代码](code/) | DA14585 固件、墨水屏驱动、日历依赖和测试 | [编译固件](#构建与验证) · [蓝牙协议](code/board2/ble/README.md) |
| [enclosure · 外壳](enclosure/) | 前框与主壳、后盖、按键帽，均为 STL 格式 | [打印尺寸与试装](enclosure/README.md) · [内部布局参考图](enclosure/layout.svg) |

配套[微信小程序](https://github.com/chen-mengyang/hm_epaper_wechat)在独立仓库维护。只打印外壳时，下载 `enclosure/` 下的三份 STL 即可，无需安装开发工具。

## 操作

1. 打开[微信小程序](https://github.com/chen-mengyang/hm_epaper_wechat)。开机页标有「微信扫一扫」时可直接用微信扫码。标有「在程序内扫码」时，先打开小程序再扫设备标签。测试预览码有时效。
2. 点「搜索附近设备」，核对开机页上的 HM42 名称。无需系统配对或注册码。首次校时前每 100 ms 广播一次，校时后每 1.5 秒广播一次。
3. 点「连接」，选择「日历校时」，点击「同步日历和时间」。最多同步 8 条日程，每条 16 字。月历标出当月有日程的日期，底部「近期日程」一行只显示最近一条，过期后自动递补。没有有效日程时月历自动占满剩余空间。点「仅校时」会保留屏内日程和每周首日。设备可离线走时，重启后需重新同步内容。
4. 选择「电子相册」可预览、调整并发送全屏照片。点「换一张」继续传图或切回日历并同步，无需重新搜索。刷新约需半分钟，期间保持供电。使用结束可点「断开」节省电量。

[蓝牙协议和开机码配置](code/board2/ble/README.md) · [旧版网页校时](code/board2/ble/web/index.html) · [V3 旧固件](code/board2/ble/release-qr-v3/)

V7 已在目标板用电脑蓝牙实测同一连接连续发送两张全屏测试图、等待前一帧刷新、再切回 8 条日程的日历。ARM 自动化测试覆盖农历闰月、节日、日程递补、跨闰日与月末的 15 天离线翻页。包含测试预览码的专用镜像只保存在本机。

## 构建与验证

在 Windows 上使用 PowerShell 7、Python 3.12、Node.js 和 GNU Arm Embedded Toolchain 10 2021.10。脚本使用默认编译器安装路径和系统微软雅黑字体。将 Renesas DA145xx SDK 6.0.22.1401 解压到 `DA145xx_SDK/6.0.22.1401/`，该目录下应有 `sdk` 和 `projects`。从仓库根目录运行以下命令。

```powershell
git submodule update --init code/refs/HMCLOCK
python -m pip install Pillow zxing-cpp qrcode
python code/board2/ble/build.py
node code/board2/ble/test_web.cjs
```

固件生成在 `code/board2/ble/out/hm42.bin`。构建不操作开发板。HMCLOCK 子模块提供日历算法与字体，版本固定到 [0d1a576](https://github.com/tpunix/HMCLOCK/tree/0d1a576da2365b7fc1efa0d9e4174b784282152a)。首次构建会生成 `code/board2/calendar/hmtime.inc`。

安装 `bleak` 后可用 `python code/board2/ble/test_ble.py --scan` 仅扫描。去掉 `--scan` 会实际写入电脑时间。安装 `unicorn` 和 `pyelftools` 后，运行 `python code/board2/ble/test_dashboard.py` 检查公历、农历和日程渲染，`python code/board2/ble/test_calendar_days.py` 检查节气和休班，`python code/board2/ble/test_receiver.py` 检查 ADC、数据传输和离线翻页。

## 文件和硬件

- [校时与固件归档](code/board2/ble/README.md) 包含镜像、校验值和烧录前提。
- [接线与屏幕测试](code/board2/README.md) 记录测试板配置。J-Link 脚本使用本机的 `tools/renesas_link/ARM/Segger/JLink.exe`。
- [RAM 月历](code/board2/calendar/README.md) 包含布局、局刷波形和早期走时测试。
- [底层驱动](code/fw/) 包含屏幕及 SPI Flash 访问代码。早期独立调试脚本不用于部署当前 BLE 固件。

仓库不包含原厂整片备份、SDK、调试工具和抓拍照片。请单独保管本板的原厂备份。烧录脚本会校验具体板型、备份和已有镜像，不可将第二镜像文件当成整片 Flash 镜像使用。
