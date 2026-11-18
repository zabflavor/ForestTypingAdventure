# 项目约定

## 编码
- 所有源文件（.cpp / .h / .txt / .md）必须保存为 **UTF-8（不带 BOM）**。
- 禁止使用 GBK / ANSI / UTF-16 编码。
- C++ 中的中文字符串必须使用宽字符字面量，如 L"得分：100"；
  字体名同样用 L"微软雅黑"。
- 读取 assets 下的文本文件时，按 UTF-8 字节读取后用 MultiByteToWideChar(CP_UTF8, ...) 转换。

## 平台
- 本项目使用 EasyX，仅在 Windows + MSVC 下编译，不要在代码中引入其他图形库。
- 修改 .vcxproj 前必须先说明理由。
