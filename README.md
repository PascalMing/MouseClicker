# 鼠标连点器 (MouseClicker)

Windows 平台原生 Win32 鼠标连点器，使用 C++17 编写，无第三方依赖，单文件 x64 可执行程序。

## 功能

- 自动连续点击鼠标左键
- 点击间隔可调：`0.01 ~ 6000` 秒/次，按 2 位小数保存（多输的位数自动四舍五入并回填到输入框），默认 `5` 秒/次（即 0.2 次/秒）
- 全局热键启停，默认 `F11`，支持在界面中改绑
- 可选窗口置顶显示
- 鼠标位置锁定（默认开启）：启动瞬间锁定的坐标，运行期间鼠标被拉回该点点击；取消勾选后跟随当前光标位置
- 配置自动保存到 `%APPDATA%\MouseClicker\settings.ini`

![界面截图](docs/screenshot.png)

## 构建

环境要求：

- Visual Studio 2022 或更新的 C++ 桌面开发工作负载（本工程按 VS 18 / MSVC 14.51 / 工具集 `v145` 验证）
- Windows SDK 10.0.26100

命令行构建：

```bash
MSBuild.exe MouseClicker.sln -p:Configuration=Release -p:Platform=x64 -m
```

产物：

```
bin\x64\Release\MouseClicker.exe
```

或在 Visual Studio 中打开 `MouseClicker.sln`，选择 `Release | x64` 生成。

## 使用

1. 双击运行 `MouseClicker.exe`。
2. 输入点击间隔（`0.01 ~ 6000` 秒/次，例如 `0.5` 表示每 0.5 秒点一次）；超过 2 位小数会四舍五入到 2 位并回填到输入框，低于 `0.01` 或高于 `6000` 的值会被拒绝并提示（不做进位）。
3. 按需勾选：
   - **启动时锁定鼠标位置**：默认勾选。运行后每次点击都会先把光标移到启动时的坐标。
     如需让点击跟随鼠标当前位置，请取消勾选。
   - **窗口置顶显示**：默认不勾选。勾选后本窗口始终位于最前，注意避免遮挡点击目标。
4. 启动方式：
   - **热键启动**：把鼠标移到目标位置，按 `F11`，立即开始点击。
   - **按钮启动**：点击"开始"，有 3 秒倒计时，请在这段时间内把鼠标移到目标位置；倒计时结束后才开始点击。再次点击按钮或按热键可取消。
5. 按 `F11` 或点击"停止"结束。

### 改绑热键

1. 点击"更改…"，状态栏提示"请按下新的热键组合，Esc 取消"。
2. 按下新的组合键：
   - 字母、数字、大部分普通键需要配合 `Ctrl` / `Alt` / `Shift` / `Win` 之一。
   - `F1` ~ `F24` 可以单独使用。
   - `Esc` 取消。
3. 若新热键已被其他程序占用，程序会提示并恢复原来的热键。

程序退出或改绑前会注销旧热键，不会长期占用 `F11`。

## 配置

配置文件位置：

```
%APPDATA%\MouseClicker\settings.ini
```

```ini
[General]
IntervalSeconds=5
FrequencyHz=0.2
LockCursor=1
Topmost=0
HotkeyModifiers=0
HotkeyVirtualKey=117
```

| 键 | 含义 |
|---|---|
| `IntervalSeconds` | 点击间隔（秒/次），按 2 位小数保存；保存与还原都以它为准，重启后界面数值与保存前一致 |
| `FrequencyHz` | 旧版兼容字段：`IntervalSeconds` 缺失时按 `1 / 频率` 还原间隔；保存时仍会同步写入，仅供旧版本读取 |
| `LockCursor` | `1` 锁定启动时的鼠标位置，`0` 跟随当前光标 |
| `Topmost` | `1` 窗口置顶，`0` 普通窗口 |
| `HotkeyModifiers` | 修饰键位掩码：`Alt=1`、`Ctrl=2`、`Shift=4`、`Win=8`，可相加 |
| `HotkeyVirtualKey` | 虚拟键码，`117` 即 `F11` |

删除该文件即可恢复全部默认值。

## 已知限制

- 点击固定为鼠标左键，不含右键、中键或键盘按键。
- 部分游戏、全屏独占程序或带反作弊机制的程序会忽略 `SendInput` 注入的点击。
- 若目标程序以管理员权限运行，Windows UIPI 可能拦截本程序的输入；此时需以管理员身份运行本程序。
- 如果弹出 UAC 提示或进入安全桌面，点击不会送达该界面。
- 锁定模式下鼠标会被持续拉回锁定点，期间无法正常移动光标，这是预期行为。
- 间隔 `0.01` 秒（即 100 次/秒）在高负载系统或省电模式下可能出现毫秒级抖动；界面标注的是目标速率，不保证硬实时。
- 窗口置顶时若覆盖了目标位置，点击会落在本窗口上，请移动窗口或取消置顶。

## 工程结构

```
MouseClicker/
├─ MouseClicker.sln
├─ MouseClicker.vcxproj
├─ src/
│  ├─ main.cpp              # 程序入口、单实例控制
│  ├─ MainWindow.h/.cpp     # 窗口、控件、DPI、倒计时、状态刷新
│  ├─ ClickerEngine.h/.cpp  # 工作线程、高精度定时器、SendInput、位置锁定
│  ├─ HotkeyManager.h/.cpp  # 全局热键注册与捕获
│  ├─ Settings.h/.cpp       # INI 配置读写与校验
│  ├─ Win32Util.h/.cpp      # 错误信息与 DPI 工具
│  ├─ resource.h
│  └─ resource.rc
├─ res/
│  ├─ MouseClicker.manifest # PerMonitorV2 DPI、Common Controls v6、asInvoker
│  ├─ app.ico
│  └─ icon-preview.png
└─ tools/
   └─ make_icon.py          # 重新生成图标（需要 Pillow）
```

## 实现要点

- 点击由独立工作线程驱动，使用 `CreateWaitableTimerExW` 高精度可等待定时器；UI 线程只负责界面与状态展示，不参与调度。
- 等待时同时监听定时器和停止事件，停止操作立即生效，不在 UI 线程调用 `TerminateThread`。
- 调度采用绝对时间点累加避免漂移；系统休眠或长时间停顿后重新对齐，不会集中补发大量点击。
- 每次点击的 `LEFTDOWN` 与 `LEFTUP` 在同一 `SendInput` 批次中提交，避免鼠标键卡在按下状态。
- 工作线程只更新原子状态；发生错误时自动停止，由 UI 定时器读取错误码并提示。
- 状态栏按需刷新：空闲时界面定时器完全停止；运行中间隔小于 1 秒/次时每秒最多重绘一次计数，大于 1 秒/次时每完成一次点击刷新一次。
- 清单声明 Per-Monitor V2 DPI 感知，锁定坐标使用物理像素，支持多显示器与负坐标。
- 命名互斥量保证单实例运行，重复启动会聚焦已有窗口。
