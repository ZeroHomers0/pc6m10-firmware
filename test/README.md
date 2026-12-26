# 固件离线测试

固件离线测试位于 `test/`，统一由 `run_tests.py` 递归发现并执行：

```bash
python test/run_tests.py
python test/run_tests.py crc16      # 按名称过滤
```

## 目录

| 目录 | 内容 |
|---|---|
| `test/equivalence/` | Unicorn 执行级测试：原 BIN vs 新 ELF 的 A/B 差分、外设写迹、协议/菜单/闭环/EEPROM/中断契约 |
| `test/static/` | 不执行机器码的静态契约：CRC 表、Modbus 映射、参数同步结构、源码可读性/格式/构建规范、CI 发布策略 |
| `test/support/` | 公共测试辅助：ELB/BIN 加载、Unicorn 执行钩子、外设模型与 A/B 支持 |

当前测试模块数量：`test/equivalence/` 79 个，`test/static/` 5 个（共 84 个，以 `run_tests.py`
实际发现结果为准）。新增、删除或重命名测试后必须同步本文档。

## 约定

- 测试通过 `firmware/build/firmware.elf`、`firmware/build/firmware.bin`、`firmware/build/firmware.map`
  与原始 `LPC1765.bin` 进行执行级比对；修改源码后先运行 `bash firmware/build.sh`。
- A/B 测试同时执行原始固件与当前编译固件；每个有界执行必须检查正常返回到哨兵地址，
  不能把执行预算耗尽当作通过。
- 仅通过编译或手写模型不构成等价性证明；修改固件逻辑/地址/读写宽度后必须运行本目录完整回归。
- 独立主验证入口：`tools/verification/verify_firmware_equivalence.py`；
  CI 软件门禁：`tools/verification/run_software_gates.py --extended`。
