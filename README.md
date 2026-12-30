# 高级语言程序设计 · 2026 期末课程设计

本项目是面向大学生的消费账单管理系统。首次加入请先看[协作说明](docs/协作.md)。

## 题目与自选场景

用编号、日期、类别、说明、金额和支付方式记录每笔消费。数字菜单已接入浏览、增删改、查询、排序、消费统计和月度预算。查询支持编号、说明关键词、类别、金额区间和月份。按月统计可查看总额、平均支出和并列最高的账单。

启动时输入已有文件路径，或直接回车新建。菜单 `9` 调用 [saveLedger](src/storage.cpp) 保存六列账单，菜单 `10` 调用 loadLedger 打开账本。失败时会给出原因，保留原账本。预算为临时试算，未写入账单文件。

[MARGIN MF-01 图形界面](prototypes/MF-01/README.md)独立编译，和终端共用同一套读写、校验、查询、排序、统计和预算函数。图形版可在 Windows 上浏览选择文件，也可输入路径。按 E 导出的单月报告仅供查看。

## 编译与运行

在仓库根目录运行。macOS、Linux 或 Git Bash 可用下面的命令。

```sh
mkdir -p build
g++ -std=c++11 -Wall -Wextra src/*.cpp -o build/course-design
./build/course-design
```

Windows PowerShell 使用以下命令。本次测试使用 MinGW.org GCC 6.3.0 和 C++11。编译后也可以双击 `build\course-design.exe`。程序会在 Windows 控制台中自动使用 UTF-8，正常退出后恢复原设置。

```powershell
New-Item -ItemType Directory -Force build
$sources = (Get-ChildItem .\src\*.cpp).FullName
g++ -std=c++11 -Wall -Wextra -Wpedantic -static -finput-charset=UTF-8 -fexec-charset=UTF-8 $sources -o build\course-design.exe
.\build\course-design.exe
```

运行后先回车创建空账本，再选 `2`，逐行输入 `11`、`2026-12-18`、`3`、`C++ 习题册`、`39.90`、`1`。录入后可试试以下操作。

- 选 `5` → `1`，输入 `11`，按编号查看这笔账单。
- 选 `5` → `2`，输入 `习题`，按原顺序显示消费说明里包含该词的所有账单。
- 选 `5` → `3`，输入 `学习` 或序号 `3`，查看学习类账单。
- 选 `5` → `4`，依次输入最低和最高金额。两端都包含在结果中，输入两次 `39.90` 可查到上面的习题册。任一处直接回车可取消。
- 选 `5` → `5`，输入 `2026-12`，按原顺序查看当月每笔消费。月份要写成两位，直接回车可返回。
- 选 `6`，先选字段（`1` 编号、`2` 日期、`3` 金额），再选方向（`1` 升序、`2` 降序）。两步都可选 `0` 返回。例如 `6 → 2 → 2` 按日期从新到旧排列，`6 → 3 → 1` 按金额从小到大排列。字段相等时保留排序前的相对顺序。排序后可选 `1` 浏览，新账单仍追加在末尾。
- 选 `7` → `2`，输入 `2026-12`，应显示 1 笔支出，共 39.90 元。
- 选 `8`，输入 `2026-12` 与预算金额（如 `50.00`、`49.87`、`39.90`、`39.89`），可分别看到正常、超 80% 预警、已用完和超支提示。
- 选 `9`，输入 `my-bills.tsv` 保存。已有路径时按回车写回原文件，输入其他路径另存。另存目标已存在时需要确认覆盖。
- 选 `10`，输入已有账本路径，直接回车取消打开。按 `L` 可逐步查看跨月查找过程。
- 选 `0` 退出。退出或切换时如有未保存修改，可输入 `0` 返回、`1` 放弃修改、`2` 先保存。保存取消或失败时继续编辑。

### 复测

2026 年 12 月 29 日在 Windows 复测通过。账单模块共 57 项，终端菜单共 34 项。图形版覆盖文件联调和 7 组预算预览测试。

在项目根目录用 PowerShell 编译并运行账单模块测试。

```powershell
New-Item -ItemType Directory -Force build
$modules = (Get-ChildItem .\src\*.cpp | Where-Object Name -ne 'main.cpp').FullName
g++ -std=c++11 -Wall -Wextra -Wpedantic -static -Isrc $modules tests/test_bill_module.cpp -o build/test_bill_module.exe
.\build\test_bill_module.exe
```

终端编译成功后在仓库根目录执行 `python -X utf8 tests/test_main_menu.py`。Windows 图形程序按[构建说明](prototypes/MF-01/README.md)生成，安装了 Chrome 与 Playwright 的开发环境可执行 `node tests/test_mf01_files.cjs` 和 `node tests/test_mf01_preview.cjs`，分别检查文件操作和实时预算预览。用例和异常路径见[交互设计](docs/终端交互设计.md)。

## 小组成员及分工

| 成员（平台用户名） | 已参与的工作 |
| --- | --- |
| AnsonZhang0129（Gitee 上为 zzzAnson） | 仓库筹备、项目设计与样例、查询与排序、图形原型与终端共享业务逻辑 |
| peterxhz | 公共数据结构、文件路径检查、账本加载与保存函数 |
| superjamesd | 终端主菜单、Windows 中文显示、预算菜单接入、联调测试与 MF-01 交互原型 |
| Frezin-bit（Gitee 上为 Frezin） | 账单增删改、字段校验和模块测试 |
| hkchen1227（Gitee） | 消费统计、分类占比和月度预算计算 |

各模块的提交记录见[小组分工与贡献表](docs/小组分工与贡献表.md)。

## 样例数据说明

[data/data.txt](data/data.txt) 有 10 笔虚构消费，跨 2026 年 11 月至 2027 年 1 月。每行按编号、日期、类别、说明、金额、支付方式排列，用制表符分隔。从项目根目录启动，输入 `data/data.txt` 加载样例。全期合计 181.60 元。加载后，选 `7` → `2`，输入 `2026-12`，应有 7 笔，合计 158.80 元。

## 阶段计划

| 阶段 | 完成时应具备的成果 | 项目标签及进度 |
| --- | --- | --- |
| M1 设计 | [场景定义书](docs/M1/场景定义书.md)、[数据文件格式](docs/M1/数据文件格式.md)、[功能模块图](docs/M1/功能模块图.svg)、[样例数据](data/data.txt) | `project-M1`，2026-12-21 补齐设计材料 |
| M2 基础实现 | 自行实现单链表，用文件加载和保存数据，实现查询和增删改 | 已接入启动加载、保存与重开，通过文件往返测试 |
| M3 完整实现 | 补齐排序、统计和至少 1 项场景特色功能，验证完整菜单、操作反馈，提交测试用例、调试记录和设计报告 | 已接入编号、日期、金额的升降序排序与月度预算，已验证完整读写流程，设计报告与项目标签待小组汇总确认 |

原有 `M1`、`M2`、`M3` 标签保留了账单增删改模块的开发记录。项目整体的阶段版本单独使用 `project-M1`、`project-M2`、`project-M3`，在相应成果齐备后同步到两个仓库。每位成员用本人账号在至少 3 个不同日期完成至少 6 次有意义的提交，提交说明写清改动内容和原因。

## 开发记录与交付

- [开发日志](docs/开发日志.md)记录设计选择、尝试和修改原因。报告至少需要 5 个真实调试问题及其解决过程。
- [测试用例表](docs/测试用例表.md)记录操作、输入、预期结果与实际运行情况。
- [小组分工与贡献表](docs/小组分工与贡献表.md)记录每位成员负责的内容和提交依据。
- 查询与排序个人讲解（张淦森，17 分 24 秒） · [下载高清原片](https://github.com/AnsonZhang0129/shu-cpp-final-project-2026/releases/download/video-query-sort-v1/query-sort-hd.mp4) · [GitHub 分段](https://github.com/AnsonZhang0129/shu-cpp-final-project-2026/tree/video-query-sort/videos/query-sort) · [Gitee 分段](https://gitee.com/zzzAnson/shu-cpp-final-project-2026/tree/video-query-sort/videos/query-sort)

最终仓库应包含源码、样例数据、README、测试用例表、开发日志及分工与贡献表。课程平台另需提交仓库链接、最终 commit hash 或 tag、按课程模板完成的设计报告 PDF、源码压缩包、可执行程序、编译运行说明及样例数据。主菜单与图形界面的 AI 辅助范围见[交互设计](docs/终端交互设计.md)，其他模块由各自负责人核实。每位成员还要录制个人讲解视频，结合自己的提交讲清关键函数、边界条件和调试问题。
