# LPC1765FBD100 固件逆向与等价源码工程（PC6M-10）

本仓库保存 PC6M-10 三相 SCR 控制板 LPC1765 固件的原始 BIN、逆向证据、可编译 GCC 工程、
执行级差分测试和验证门禁。固件源码已按标准嵌入式 C 工程结构整理，行为与原 BIN 保持等价。

## 快速开始

```bash
cd firmware && bash build.sh && cd ..
python test/run_tests.py
python tools/verification/verify_firmware_equivalence.py
python tools/verification/run_software_gates.py --extended
```

- AI/维护者先读 `AGENTS.md`；文档索引见 `DOCUMENTATION_INDEX.md`。
- 固件工程结构、构建和测试见 `firmware/README.md`。
- 编码规范见 `docs/project/CODING_STANDARD.md`，架构说明见 `docs/project/ARCHITECTURE.md`。
- 本次标准结构重构映射见 `docs/project/REFACTOR_TRACEABILITY_2026-12-26.md`。
- 原始逆向证据见 `evidence/README.md`，测试说明见 `test/README.md`。

构建产物输出到 `firmware/build/`；原始 `LPC1765.bin`、证据和历史文档保持只读，不参与日常构建。
