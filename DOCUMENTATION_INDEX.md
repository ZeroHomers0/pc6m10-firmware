# 文档索引

> **2026-12-26 标准结构重构**：[编码规范](docs/project/CODING_STANDARD.md)、[架构与目录结构](docs/project/ARCHITECTURE.md)、[重构追溯与验证](docs/project/REFACTOR_TRACEABILITY_2026-12-26.md)。活动固件改为 `firmware/{include,src,generated,startup,linker,build}` 标准分层；地址映射统一为 `include/memory/firmware_memory_map.h` 左值宏；函数/类型/枚举/常量/字符串宏统一命名并清理逆向过程注记；构建产物在 `firmware/build/`。完整回归 84/84、原 BIN A/B 与扩展软件门禁通过；BIN 64420 B，SHA-256 `aaf87de6…63842e`；未烧写/实机。

> **2026-12-01 双语菜单固件**：[设计、中英对照与验证](docs/analysis/BILINGUAL_MENU_2026-12-01.md)。基本参数第 9 项新增语言选择，English 模式按 162 条地址映射替换显示串；语言存 EEPROM 0xff。构建 text 63948/data 0/bss 2192、BIN 64508 B、SHA `BE41E34B…B55C50`；完整原 BIN A/B 与双语专项通过，未烧写/实机。维护说明见 [双语界面维护](docs/analysis/BILINGUAL_UI_MAINTENANCE.md)。

> **2026-11-18 CI目录适配**：[首轮远端失败、修正与任意目录名A/B验证](docs/analysis/CI_CHECKOUT_PORTABILITY_2026-11-18.md)。本地完整门禁结果保留；修正两处目录名假设，等待对应提交远端复跑。

> **2026-11-18 软件压力与CI门禁**：[范围、模型与结果](docs/analysis/SOFTWARE_STRESS_AND_CI_2026-11-18.md)。71例共享状态交错、35例EEPROM提交切点、6条长序列10980事件均通过；回归83/83，完整门禁7/7，实际加载镜像核对与负向控制通过。业务源码/BIN未变，未烧写；CI分支测试与main发布已分离，远端结果以对应Actions为准。

> **2026-11-18 最终软件复核清单已完成**：[最终报告与范围声明](docs/analysis/FINAL_SOFTWARE_REVIEW_2026-11-18.md)。未解释候选/未分类函数/未分类干预均0；当前模块集合78/78、完整原BIN A/B及授权定制通过。修复异常项号标题上界和认证GPIO读取副作用；本批新镜像未烧写、未提交/推送。原候选仍如实保留1项受控帧不可达出口与2项CRC误反汇编；不是全状态数学等价或实机证明。下方各批“未完成”均为当时记录。

> **2026-11-18 剩余分支第六批**：[通信/银行/PID档位、菜单边界与GPIO读写定向复核](docs/analysis/BRANCH_GAP_AUDIT_2026-11-18.md)。新增关闭204个双出口缺口，剩余135个候选；回归71/71及完整原BIN A/B通过，未发现新业务差异，业务源码/BIN未变。本批没有烧写，已有烧写记录保留；全方案仍未全部验收。

> **2026-11-18 最新6M固件已烧写**：用户确认断开市电/门极/负载、仅限流控制电。仓库J-Link（609799999，SWD 100kHz）完整256KiB备份及verifybin通过后，烧写当前构建60580字节，SHA-256 `3A5C87633F7BC2A5D96007EFE7A6A62E31ED236A806B793E79D3852F6D458580`（text 60020/data 0/bss 2188）。烧前回归66/66、完整原BIN A/B通过；烧后verifybin与整片读回逐字节核对通过，其余Flash全FF，CRP=FFFFFFFF。备份、固定固件、日志与manifest在 `backup/flash_2026-11-18_latest/`（不提交备份）。未驱动nRESET运行重启，等待用户物理断电上电及实机冒烟确认。

> **2026-11-18 状态机/故障复位第五批**：[连续启停、复位喂狗与受控外设模型](docs/analysis/STATE_LIFECYCLE_AUDIT_2026-11-18.md)。108链28728拍、72例故障复位/禁用、运行统计与同步恢复、52组ISR调度；修复验证器钩子泄漏。回归65/65、完整原BIN A/B及定制专项通过，业务源码/BIN未变，未烧写；全方案剩余边界见报告与manifest。

> **2026-11-17 菜单/通信第四批**：[通信状态副作用修复与最终验证](docs/analysis/MENU_MODBUS_AUDIT_2026-11-17.md)。菜单14688例、通信5002例、回归61/61与完整原BIN A/B通过；未烧写/实机，全部软件验收仍未完成。

> **2026-11-17 输出/保护第三批**：[输出级全部150个条件分支双出口与连续故障封锁](docs/analysis/OUTPUT_PROTECTION_AUDIT_2026-11-17.md)。边界11494例、持续故障链284条、回归56/56；未发现新业务差异，固件未变。全程序其它缺口仍待验证，未烧写/实机。

> **2026-11-17 软件复核第二批**：[执行范围、真实差异与未关闭缺口](docs/analysis/SOFTWARE_REVALIDATION_2026-11-17.md)。六相回归54/54与原BIN A/B通过；新增连续流程、持久介质、复位链及有限ISR抢占验证，分支/测试干预台账仍有待关闭条目，不代表实施方案全部验收。未烧写/实机。

> 最后更新：2026-11-18。当前进度优先级：`AGENTS.md` → 本文 → `docs/project/PROJECT_STATUS.md` → 历史文档。
>
> **2026-09-02 结论**：自编译固件已烧写入板并经用户直接实机测试通过（含产品信息定制、X/O
> 字形修复与电话行宽修正后的最终固件）。**W8 分级实测流程未按计划执行、已废弃**——用户未按
> W8 分级流程测试；`docs/w8/` 下 W8 分级文档保留为历史流程档案，进度以 `AGENTS.md` 与本文为准。

> **2026-11-13 菜单文字定制**：α 的 min/max 下标、主从移相、相位补偿及远程/面板选项已构建并完成离线验证，已于2026-11-13通过J-Link烧写并完成整片读回核对，待用户物理断电上电与功能冒烟确认。当前固件尺寸与 SHA 以 `AGENTS.md` 为准。完整回归 26/26，原 BIN A/B 全套与菜单专项验证通过。新增字形统一保存在 `firmware/src/02_lcd_display.c`；专项入口 `tools/verification/verify_menu_text.py`。

> **2026-11-13 背光定制**：无按键操作约20秒熄灭背光，按键重新计时；已于2026-11-13通过J-Link烧写并完成整片读回核对，待用户物理断电上电与功能冒烟确认。执行专项 `tools/verification/verify_backlight_timeout.py`。

> **2026-11-14**：菜单标题改为“同步校准”，新增同/步字形；当前构建见 `AGENTS.md`，已烧写并完成整片读回核对，待用户物理断电上电与显示确认。

> **2026-11-16**：修复六相点动端子启停事件码5/6与状态机7/8不匹配，新增原BIN边界矩阵1176＋88例，未烧写。当前哈希见 `AGENTS.md`。

> **2026-11-16 菜单文案**：模选/解限、瞬动/保持、同步参数校准；字形与专项已更新，尚未烧写。当前构建见 `AGENTS.md`。

> **2026-11-16 第二轮精读修复**：逐模块精读并回查反汇编，又修复 5 类功能/状态差异与 6 类结构差异（显示列宽/单位/DISABLED、control_mode==2 重算范围、枚举越界、擦除项号、兜底超时），见 [第二轮修复验证](docs/analysis/PC6M_AUDIT_FIXES_2_2026-11-16.md)。

> **2026-11-16 审计修复**：原BIN对照发现的8类差异已修复，见 [修复验证](docs/analysis/PC6M_AUDIT_FIXES_2026-11-16.md)。[原始审计](docs/analysis/PC6M_FULL_CODE_AUDIT_2026-11-16.md)保留当时事实；不把有限矩阵通过解释为全量形式化等价。

- **2026-11-17 保护页第 3 页上界 + 枚举越界绘制**：全屏显示调用矩阵发现屏号 4 项号 12..16 多画第 3 页，按原 BIN 0x84FC/0x8504 限定 8..11（`test/emulation/test_menu_page_bounds.py` 72/72）；又按用户实测修掉通信校验/校验位/控制方式等越界值仍绘制「关闭」的问题（`test/emulation/test_enum_range_equivalence.py` 27/27）。构建 text 59852、SHA `0C7B6539…AFBD8EA`；未烧写。

- **2026-11-17 独立复核与新差异修复**：见 [双项目复核报告](docs/analysis/INDEPENDENT_REPAIR_REVIEW_2026-11-17.md)；PID符号边界、六相显示低字节读取与独立执行完成门禁已修复。当前构建以AGENTS.md为准；未烧写。

## 当前文档

| 主题 | 文档 |
|---|---|
| 软件设计及开发文档 | `docs/project/PC6M10_软件设计及开发文档_V1.1.docx`（产品背景、软件架构、模块设计、接口、开发、测试与烧写） |
| 软件设计文档生成脚本 | `tools/docs/generate_pc6m_software_design_doc.py`（可重建 Word，支持 `--output` 指定输出路径并执行结构、禁用表述和标题字体检查） |
| AI 逆向与重建总指南 | `docs/analysis/REVERSE_ENGINEERING_AI_GUIDE.md`（项目结构、证据链、A/B 差分方法、构建烧写、历史陷阱） |
| 双语菜单设计与验证（2026-12-01） | `docs/analysis/BILINGUAL_MENU_2026-12-01.md` |
| 双语界面维护说明 | `docs/analysis/BILINGUAL_UI_MAINTENANCE.md` |
| 构建与烧写操作 | `操作文档.md`（构建命令 + ISP 烧写 + SWD 烧写） |
| 项目状态 | `docs/project/PROJECT_STATUS.md` |
| 可读性重构记录（2026-09-04） | `docs/project/READABILITY_REFACTOR_2026-09-04.md` |
| 官方开发板 VS Code 调试环境（**仅官方板**，不适用 PC6M-10 目标板） | `docs/project/OFFICIAL_DEVBOARD_DEBUG_2026-09-05.md` |
| 人工可读化二阶段计划与实施状态 | `docs/project/HUMAN_READABLE_REFACTOR_PLAN_2026-09-04.md` |
| 固件编译配置与警告策略 | `firmware/COMPILER_PROFILE.md` |
| 应用指南 | `docs/project/APPLICATION_GUIDE_2026-08-21.md` |
| 数据段 | `docs/project/DATA_SEGMENT_2026-08-21.md` |
| 硬件印证 | `docs/analysis/HARDWARE_VERIFICATION_2026-08-20.md` |
| I2C/参数 | `docs/analysis/I2C_PARAM_SYNC.md` |
| UART3/Modbus | `docs/analysis/UART3_PROTOCOL.md` |
| 状态机 | `docs/analysis/STATE_MACHINE_ANALYSIS.md` |
| 菜单参数 | `docs/analysis/MENU_PARAMETER_MAPPING.md` |
| PC12M-2 测试覆盖复查（任务 #4，113/113） | `docs/analysis/PC12M2_TEST_COVERAGE_REVIEW.md` |
| PC12M-2 W8 问题复查（任务 #5） | `docs/analysis/PC12M2_W8_ISSUES_REVIEW.md` |

> 说明：`docs/analysis/PC12M2_*` 两份为 PC12M-2（十二相）项目的复查产出，存于本仓
> `docs/analysis/`（用户授权），仅作十二相侧结论记录，不影响本仓六相源码与 W8 结论。

## W8 实机验证

按顺序阅读（**W8 分级实测已废弃**——用户未按分级流程测试，实机测试已直接通过；下列 W8 文档
仅为历史流程/记录档案，不再作为进度来源；职责分工见 `AGENTS.md`「W8 文档职责分工」）：

1. `docs/w8/W8_TEST_MASTER.md`（历史流程 + 阶段档案：阶段 0-4 必检项、通过标准、记录索引；顶部已加废弃说明）
2. `docs/w8/W8_ONBOARDING_2026-08-22.md`
3. `docs/w8/W8_PRE_HARDWARE_VALIDATION_2026-08-23.md`
4. `docs/w8/W8_HARDWARE_TEST_2026-08-22.md`
5. `docs/w8/W8_SOFTWARE_OPERATION.md`
6. `docs/w8/W8_JLINK_DEBUG_2026-08-24.md`
7. `docs/w8/W8_ISP_FLASH_2026-08-26.md`（ISP 擦除、SWD 恢复、自编译固件 CRP 风险与实机经验）
8. `docs/w8/W8_POST_FLASH_2026-08-26.md`（自编译固件 CRP 修复后 SWD 烧写入板、MEMMAP 排查与板上状态）
9. `docs/w8/W8_DISP_SEL_FIX_2026-08-27.md`（case1 首页上下键无效：三分支 FAULT 门控修复 + DISP_SEL=控制方式 破译）
10. `docs/w8/W8_ISSUE_LOG_2026-08-27.md`（烧录测试全流程问题回顾时间线，**暂未完结**，随调试持续追加）
11. `docs/w8/W8_STAGE1_CLOSE_STAGE2_2026-08-27.md`（阶段1 收尾：SRAM 哨兵栈水位 + 继电器误吸合实机步骤；阶段2 三相同步启动清单）
12. `docs/w8/W8_ISSUE_FIX_2026-08-28.md`（问题修复：case3 编辑态不闪烁 + 恒流 LED/主屏开环 LED 错译）
13. `docs/w8/W8_ISSUE_FIX_2026-08-30.md`（问题修复汇总：6 项实机问题——不闪烁/恢复出厂"M"/Modbus 大端/PID BY DESIGN/控制方式互斥/复位"重启"字样）
14. `docs/w8/W8_STAGE2_CODE_PREPLAN_2026-08-27.md`（阶段2 代码级预案：触发架构/引脚修正/模式表/2-1..2-6 上机预期，离线产物）
15. `docs/w8/W8_ISSUE_FIX_2026-09-01.md`（产品信息屏厂商 X/O 显示修复 + 字形风格修正 + 电话行宽修正）

## 证据与历史

- 原始硬件证据：`evidence/hardware/README.md`。
- 原始反编译和反汇编：`evidence/README.md`。
- 历史计划、项目全史和时间点审计：`docs/history/`；仅供追溯。
- 目录用途总览：`docs/README.md`、`tools/README.md`、`test/README.md`。

- [2026-11-17 第二路闭环反馈复制修复及原BIN验证](docs/analysis/PC6M_FEEDBACK_FIX_2026-11-17.md)

- **2026-11-17 烧写记录**：PC6M提交24cbbad（E843035C…9022B2）已通过J-Link烧写、整片备份及读回校验；CRP全FF。记录在 `backup/flash_2026-11-17_feedback_fix/manifest.json`（本地备份不上传）。待用户物理断电上电确认。

- **2026-11-17 异常应答功能码 func+0x80**：异常应答功能码改为 8 位加法回绕，新增 `test/emulation/test_exception_func_code.py`；构建 text 59804（SHA `38B3EB17…C405F7`），未烧写。

- [2026-11-17 最新提交联合复核与执行完成门禁](docs/analysis/JOINT_VALIDATION_2026-11-17.md)

- **2026-11-17 校准结果页枚举越界绘制修复**：屏 0x63 急停/辅助模式取 ≥3 时原 BIN 不绘制选项（`0x5D94`/`0x5E12` 的 `cmp #2; bne`），源码末支 `else` 改为 `else if (... == 2)`；状态机参数档扩到 18 档后全屏矩阵 117810 例 bad=0，枚举越界专项 47/47、回归 35/35、原 BIN A/B 全 PASS。构建 text 59892（SHA `7AD41A4B…664C744D`，60452 B），提交 `f3e78df`，未烧写。

- **2026-11-17 寄存器命名与 Modbus 索引订正**：SCS(0x400FC1A0, bit5=OSCEN) 与 CLKOUTCFG(0x400FC1C8) 原名误标为 PLL1 锁相/PCLKSEL1 别名，crc16 两表字节角色、uart3 池槽地址当数据地址、gpio0_input_init 位号、timer0 中断号一并订正；modbus_read_reg/modbus_write_multi 按原机 ldrb 截断后索引。构建 text 59900（SHA `B20C67A1…5FBA92B`，60460 B），提交 `b5f6868`，回归 35/35、原 BIN A/B 全 PASS，未烧写。

- **2026-11-17 立即数（阈值）差分全量审计**：以「比较类指令立即数集合差」独立排查 87 个函数，68 条候选与状态机（GCC 已拆成 7 个符号）整体集合差全部定性为等价改写（位测试移位化、`>=N` 与 `>N-1`、逐值比较改区间比较、switch 降级形式），未发现新的阈值/边界差异。状态机全矩阵累计 302940 例 bad=0。详见 [PC6M_IMMEDIATE_DIFF_AUDIT_2026-11-17.md](docs/analysis/PC6M_IMMEDIATE_DIFF_AUDIT_2026-11-17.md)。

- [PC6M-10 初始化/底层 I/O 执行级覆盖补齐（2026-11-17）](docs/analysis/PC6M_INIT_TRACE_2026-11-17.md)

## 差异消除实施方案（2026-11-17）

[PC6M／PC12M 固件逻辑差异消除与缺陷修复实施方案](docs/project/FIRMWARE_EQUIVALENCE_REMEDIATION_PLAN_2026-11-17.md)：以证据修正行为和验证失真，保留认证放行与已授权定制，不以删除代码或证据完成任务。该文件为实施设计，仅做代码/模拟验证，不包含实机验证或烧写，不代表已完成全量验收。

- [数字格式化直接执行复核](docs/analysis/NUMERIC_LEAF_AUDIT_2026-11-18.md)：900例字符调用契约与增量分支证据。
