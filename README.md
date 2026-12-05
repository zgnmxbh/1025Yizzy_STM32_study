# 1025Yizzy_STM32_study

STM32 学习笔记与例程代码库。基于 **STM32F103ZE**（Cortex-M3，Keil MDK / RVMDK uv4）的代码模板工程。

## 目录结构

| 目录 | 说明 |
| --- | --- |
| `User/` | 用户代码：`main.c`、中断服务 `stm32f10x_it.c`、`stm32f10x_conf.h` 等 |
| `Libraries/CMSIS/` | Cortex-M3 内核文件、启动文件（`startup_stm32f10x_*.s`）、`system_stm32f10x.c` |
| `Libraries/FWlib/` | STM32F10x 标准外设库（`inc/` 头文件，`src/` 源文件） |
| `Project/RVMDK（uv4）/` | Keil 工程文件 `iSO-STM32.uvprojx`，双击即可打开 |
| `Output/` | 编译输出（`.hex`、`.o`、`.crf` 等，已忽略，不入库） |
| `Listing/` | 编译列表文件（已忽略） |
| `keilkill.bat` | 清理 Keil 编译中间文件的批处理脚本 |

## 开发环境

- 芯片：STM32F103ZE（Flash 512 KB / RAM 64 KB）
- IDE：Keil MDK（uVision 4 及以上，工程为 `.uvprojx` 格式）
- 库：STM32F10x Standard Peripheral Library + CMSIS
- 调试器：J-Link（可选，`JLinkSettings.ini` 未入库）

## 使用方法

1. 克隆仓库：

   ```bash
   git clone https://github.com/zgnmxbh/1025Yizzy_STM32_study.git
   ```

2. 用 Keil 打开 `Project/RVMDK（uv4）/iSO-STM32.uvprojx`；
3. 编译后会在 `Output/` 生成 hex 文件，可下载到开发板运行。

## 说明

- 编译产物、Keil 用户界面布局文件（`*.uvgui.*`）、J-Link 本地配置等均已在 `.gitignore` 中排除。
- 提交规范：`git add .` → `git commit -m "说明"` → `git push`。

## License

参见 [LICENSE](LICENSE)。
