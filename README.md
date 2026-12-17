# 奶蛙 · 弹簧马

Windows x64 透明桌宠。下载 ZIP 并解压，双击 `Milk.exe`。

- [展示与实机演示](https://averyjenner.github.io/naiwa-home/)
- [下载与 SHA-256](https://github.com/AveryJenner/naiwa-home/releases/tag/v1.0.0)

| 操作 | 效果 |
| --- | --- |
| 短按奶蛙或小马 | 推动弹簧，释放后自然衰减 |
| 拖拽奶蛙或小马 | 按鼠标方向前后左右弯曲，松手回弹 |
| 左键拖底座 | 移动桌宠和阴影 |
| 右键点按桌宠 | 打开退出菜单 |
| 右键拖动桌宠 | 移动桌宠 |

模型、配色、骨骼权重和纹理图集打包在 `src/model.bin` 中。运行时使用 Direct3D 11，模型和阴影各自有透明窗口，空白处和阴影可穿透点击。

## 构建

安装 Visual Studio 2022 Build Tools 的 C++ 桌面开发组件和 Windows SDK。使用 PowerShell 在仓库根目录运行下列命令。生成的程序位于 `bin/Milk.exe`。

```powershell
.\src\build.cmd
```

[验收记录与复测命令](VALIDATION.md)
