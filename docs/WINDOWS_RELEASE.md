# Windows x64 构建与运行

## 从源代码打包

1. 在 Windows 安装 Visual Studio 2022 的“使用 C++ 的桌面开发”，包括 MSVC v143 和 Windows SDK。安装 EasyX 时选择对应的 VS 2022 工具链，确保提供 x64 头文件和库。
2. 从仓库根目录用 PowerShell 运行下方命令。脚本定位 MSBuild，在新的临时目录编译 Release x64，然后将 exe 和完整 assets 目录打成一个 ZIP。命令输出压缩包的具体路径。

   ```powershell
   .\tools\Build-Release.ps1 -OutputDirectory "$env:USERPROFILE\Downloads"
   ```

3. 将 ZIP 解压到新目录，打开里面的 ForestTypingAdventure 文件夹，双击 ForestTypingAdventure.exe。请将 assets 保持在 exe 旁边。使用终端时先切换到该文件夹，再启动 exe。直接使用 Visual Studio 调试时，工作目录选包含 assets 的项目目录。

## 玩家操作

- 开局选通关或生存，再选词库。词库菜单可切换难度和提示模式，或导入 UTF-8 文本。每个词条占一行，中文释义和英文之间按一次 Tab。
- 听音使用系统已安装的 SAPI 英语语音，空格重听。Windows 的语音设置可添加英语语音；语音不可用时可选择中文提示继续。
- 成绩和练习记录保存在当前用户的 `%LOCALAPPDATA%\ForestTypingAdventure`。转移到新电脑时可在游戏关闭后复制这一目录。

## 发布验收

按 [TESTGOAL.md](TESTGOAL.md) 的 Day 27–34 在目标 Windows 机器验收，记录构建所用的提交、系统版本、语音和结果。重点覆盖解压后独立启动、两种玩法与两种提示的组合、实际英语发音、禁用英语语音后的提示、Esc、连续重开和跨进程历史。运行包与验收记录应对应同一个提交。

## 本次候选版验证记录

候选代码位于本次 PR 的提交，基础版本为 `0b9470e`。Linux C++14 测试用模拟的 Windows、EasyX、语音和时钟接口运行游戏主循环，未模拟真实图像输出和扬声器音频。

| 检查 | 结果 |
| --- | --- |
| 通关、生存分别使用中文和听音提示 | 四种组合均走到结算；通关覆盖双 Boss，生存覆盖难度增加和重开 |
| 自定义词库、长词、英语语音不可用 | 导入和长词用例通过；模拟缺少语音时可使用中文提示 |
| 空输入失败、重启后浏览历史 | 空输入结算正常，重启后可打开历史界面 |
| 八个内置词库 | 检查 96 个词条；固定种子分档抽样覆盖所有词条，未出现相邻重复 |
| Windows x64 发布包、SAPI 实际发音、EasyX 布局、干净目录启动 | 待 Windows 实机执行，当前环境未生成已验收的 exe |
