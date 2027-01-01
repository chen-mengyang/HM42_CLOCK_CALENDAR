# HM42 Calendar

4.2 英寸 400 × 300 黑白红墨水屏，主控 DA14585。V4 支持微信校时、家庭信息板和电子相册。小程序保留手机实时时钟，墨水屏显示月历、农历、天气和近期日程，跨日全刷，无分钟局刷。照片模式保留一张完整画面，直至用户发送新内容或设备重新上电。

## 操作

1. 打开[微信小程序](https://github.com/chen-mengyang/hm_epaper_wechat)。开机页标有「微信扫一扫」时可直接用微信扫码。标有「在程序内扫码」时，先打开小程序再扫设备标签。测试预览码有时效。
2. 点「搜索附近设备」，核对开机页上的 HM42 名称。无需系统配对或注册码。首次校时前每 100 ms 广播一次，校时后每 1.5 秒广播一次。
3. 选择「日历」并同步，或选择「电子相册」预览、调整并发送。数据经蓝牙本地传输。天气来自手机按需查询或手填，不联网时照常显示日历。刷新约需半分钟，期间保持供电。

[蓝牙协议和开机码配置](board2/ble/README.md) · [旧版网页校时](board2/ble/web/index.html) · [V3 旧固件](board2/ble/release-qr-v3/)

V4 已在目标板用 BLE 实测接收两平面 30000 字节画面、切换 1056 字节日历、断开和校验错误处理。手机微信已确认能搜索到新名称并发送。包含测试预览码的专用镜像只保存在本机。

## 构建与验证

在 Windows 上使用 PowerShell 7、Python 3.12、Node.js 和 GNU Arm Embedded Toolchain 10 2021.10。脚本使用默认编译器安装路径和系统微软雅黑字体。将 Renesas DA145xx SDK 6.0.22.1401 解压到 `DA145xx_SDK/6.0.22.1401/`，该目录下应有 `sdk` 和 `projects`。从仓库根目录运行以下命令。

```powershell
git submodule update --init refs/HMCLOCK
python -m pip install Pillow zxing-cpp qrcode
python board2/ble/build.py
node board2/ble/test_web.cjs
```

固件生成在 `board2/ble/out/hm42.bin`。构建不操作开发板。HMCLOCK 子模块提供日历算法与字体，版本固定到 [0d1a576](https://github.com/tpunix/HMCLOCK/tree/0d1a576da2365b7fc1efa0d9e4174b784282152a)。首次构建会生成 `board2/calendar/hmtime.inc`。

安装 `bleak` 后可用 `python board2/ble/test_ble.py --scan` 仅扫描。去掉 `--scan` 会实际写入电脑时间。运行 `python board2/ble/test_dashboard.py` 检查月历日期、日程及天气渲染，需要 `unicorn` 和 `pyelftools`。

## 文件和硬件

- [校时与固件归档](board2/ble/README.md) 包含镜像、校验值和烧录前提。
- [接线与屏幕测试](board2/README.md) 记录测试板配置。J-Link 脚本使用本机的 `tools/renesas_link/ARM/Segger/JLink.exe`。
- [RAM 月历](board2/calendar/README.md) 包含布局、局刷波形和早期走时测试。
- [底层驱动](fw/) 包含屏幕及 SPI Flash 访问代码。早期独立调试脚本不用于部署当前 BLE 固件。

仓库不包含原厂整片备份、SDK、调试工具和抓拍照片。请单独保管本板的原厂备份。烧录脚本会校验具体板型、备份和已有镜像，不可将第二镜像文件当成整片 Flash 镜像使用。
