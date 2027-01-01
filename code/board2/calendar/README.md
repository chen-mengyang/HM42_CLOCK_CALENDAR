# HMCLOCK 4.2 英寸 RAM 月历

## 自动走时

在工程根目录使用 PowerShell 7。先编译，再连接 DA14585。默认首次启动刷新整屏，用于清除此前积累的残影。只有屏幕已是当天的同版日历时，才可用 `./code/board2/calendar/run.ps1 -KeepCalendar` 跳过首次三色刷新。

    ./code/board2/calendar/build.ps1 -Live
    ./code/board2/calendar/run.ps1
    ./code/board2/calendar/status.ps1 -TimeoutSec 70

若原厂程序已休眠，编译后用 `./code/board2/calendar/wake.ps1` 代替上面后两步。在脚本等待时重启控制板电源。脚本在 5 分钟内轮询 J-Link，使用已编译的 `code/board2/read.bin` 检查新板 Flash 型号和屏幕配置，匹配后才加载日历，最后回读首次刷新状态。请勿同时运行多个连接脚本。

下载前将 CPU 暂停在镜像外，完成 RAM 回读校验后复位并再次校验。程序收到电脑本地日期和本分钟内的毫秒数后独立运行，无需电脑逐分钟发图。只运行在 RAM，断电后需要重载。未接入 BLE 校时。

|触发条件|刷新区域|双平面像素数据|
|---|---|---|
|普通分钟|分钟个位，56×80|1,120 字节|
|逢十分钟|分钟两位，112×80|2,240 字节|
|整点|完整时间，240×80|4,800 字节|
|午夜、默认首次启动|三色整屏，400×300|30,000 字节|

在 `live.c` 中，局刷先将红平面填为屏蔽值，再开放时钟窗口。用两段时长相等的反相和正相脉冲重写一个完整数字，窗口之外的两组波形保持零驱动。时钟之外的日历无需传输。波形表为本屏实测的 70 字节，沿用屏幕自身电压、帧率和 VCOM。实物上预计有短暂的局部反相。此行为与旧版只改差异像素的局刷不同。

`clock.h` 用 32.768 kHz 晶振驱动 Timer0，首个间隔对齐十秒边界，此后每十秒唤醒计数，整分钟才给屏幕供电。等待期间使用 WFI，关闭 16 MHz 晶振。屏幕 BUSY 释放后发出深睡命令再切断 EN，外部 Flash 读完配置即进入掉电模式。主控仍保留 RAM 和定时器，待机电流及电池寿命尚未实测。

`status.ps1` 以 50 kHz SWD 读取状态，不暂停 CPU。Updates 为刷新次数，PlaneBytes 为双平面传输字节数，BusyMs 为按 10 毫秒轮询估计的忙时，SlowClock 与 PanelOff 分别来自时钟寄存器和屏幕电源 GPIO。时钟校验可在安装 unicorn 和 pyelftools 的 Python 环境下执行 `python code/board2/calendar/test_live.py`，脚本用编译出的 ARM 代码跑 1,441 次分钟切换，逐次对照完整重绘结果。模拟器不验证墨水颗粒的光学效果。

## 实测记录

在 2027-01-01 的 RAM 测试中，电脑于 09:59:03 下发一次时间。随后相机分别拍到 09:59、10:00 和 10:01。10:01 的回读显示已刷新 3 次，最近一次为个位局刷，发送 1,120 字节，BUSY 约 1.39 秒，主控回到低频等待，屏幕电源已关闭。用完整三色波形做首次刷新，之后只在午夜更新整屏。

## 静态单帧预览

本版只在 DA14585 上运行一帧。年月日与时分来自电脑本地时间，默认年限 2025–2051。板上按 HMCLOCK 的日期基点递推星期、农历，查节气与节日，并生成 400×300 黑白红位图。按星期一开头，周末红字，当天反白。没有接入 BLE 对时、周期刷新、低功耗唤醒或掉电自启动。刷新后屏幕关闭供电，主控仍停留在调试循环中。

在工程根目录用 PowerShell 7 分步执行。先检查 preview.png，再执行最后一步。若价签已重新上电并进入休眠，可能需要在连接时给价签重新上电。

    ./code/board2/calendar/build.ps1
    ./code/board2/calendar/prepare.ps1
    ./code/board2/calendar/preview.ps1
    ./code/board2/calendar/display.ps1

prepare.ps1 可加 -At '2027-05-31 09:08' 测试指定日期。它回读程序并逐字修复 RAM 传输差异，校验后运行，向 0x07FC8030 写入时间，在屏幕上电前核对板端公历和农历。preview.ps1 连续读出两份一致的帧，导出 PNG。display.ps1 发出一次显示请求，确认 BUSY 完成。复测时先执行 prepare 和 preview。

## 代码来源和内存

- build.ps1 从本地 code/refs/HMCLOCK/src/user_custs1_impl.c 提取独立的日期、农历、节气和节日函数，生成 hmtime.inc。提取范围针对当前版本。字体来自 HMCLOCK 的 sfont16.h 和 font66.h。
- layout.h 按 HMCLOCK 的字形格式绘制。月视图按 4、5、6 行自适应，采用经过本板验证的红色平面编码。节气沿用原项目近似计算，预览未校验全年节气。
- 复用 code/board2/panel.c 的握手、刷新与关屏流程。仅 HM_CALENDAR 构建启用月历。没有链接 HMCLOCK 自烧录、OTA 和 Flash 擦写代码。
- 代码和数据位于 0x07FC0000，栈顶 0x07FC7FF0，状态区 0x07FC8000。两平面分别从 0x07FC8400 和 0x07FCBE98 开始，每平面 15000 字节。calendar.bin 为 RAM 裸镜像，不可直接烧进 Flash。
