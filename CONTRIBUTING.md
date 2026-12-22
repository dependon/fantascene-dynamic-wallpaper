# 开发与提交规范

## 测试要求（强制）

1. **新增功能必须同时新增测试用例**：在 `tests/` 下补充覆盖新行为、边界条件和失败路径的 Qt Test 用例（可新增 `tst_xxx` 子目录，或补充到已有用例）。
2. **修复缺陷必须补充回归测试**：用例需能在修复前失败、修复后通过。
3. **每次提交代码前必须运行完整测试套件并全部通过**：

   ```bash
   ./tests/run_tests.sh
   ```

   只有输出 `ALL UNIT TESTS PASSED` 才允许提交；任何用例失败都不得提交（也不要绕过钩子）。
4. 提交前请同时确认测试文件已加入 `tests/tests.pro` 的 `SUBDIRS` 以及 `tests/run_tests.sh` 的测试列表。

## 提交钩子

仓库提供 `.githooks/pre-commit`，提交前自动执行 `tests/run_tests.sh`，失败会阻止提交。首次克隆后启用一次：

```bash
git config core.hooksPath .githooks
```

该钩子与 CI 使用同一测试脚本，本地通过即代表提交检查通过。
