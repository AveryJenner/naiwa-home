<p align="center">
  <img src="docs/readme-cover.png" width="920" alt="奶蛙 · 弹簧马，Windows x64 v1.0.4。点一下，就晃起来。">
</p>

<p align="center">
  点按给弹簧一个推力，拖动奶蛙或小马可以前后左右摆动，<br>
  松手后慢慢回稳。
</p>

<p align="center">
  <a href="https://github.com/AveryJenner/naiwa-home/releases/download/v1.0.4/NaiwaHome-Windows-x64.zip"><img src="docs/download-windows.png" width="224" alt="下载 Windows x64 版 ZIP"></a>
</p>

<p align="center">
  解压后双击 <code>Naiwa.exe</code>。<br>
  <a href="https://github.com/AveryJenner/naiwa-home/releases/tag/v1.0.4">发布记录与 SHA-256</a>
</p>

## 实机演示

<p align="center">
  <img src="docs/demo.gif" width="288" alt="奶蛙实机演示，依次点按、横拉和上提，松手后回弹">
  <br>
  <a href="https://averyjenner.github.io/naiwa-home/#demo-title">观看完整录屏（33 秒）</a>
</p>

| 操作 | 效果 |
| --- | --- |
| 点按奶蛙或小马 | 给弹簧一个推力 |
| 向上拖奶蛙 | 臀部离开蓝鞍，双手保持抓握 |
| 拖拽奶蛙或小马 | 沿鼠标方向摆动，松手回弹 |
| 左键拖底座 | 移动整个桌宠和阴影 |
| 右键点按桌宠 | 打开退出菜单 |
| 右键拖动桌宠 | 移动整个桌宠 |

模型、配色、骨骼权重和纹理图集打包在 `src/model.bin` 中。运行时使用 Direct3D 11，模型和阴影各自有透明窗口，空白处和阴影可穿透点击。

## 构建

安装 Visual Studio 2022 Build Tools 的 C++ 桌面开发组件和 Windows SDK。使用 PowerShell 在仓库根目录运行下列命令。生成的程序位于 `bin/Naiwa.exe`。

```powershell
.\src\build.cmd
```

[验收记录与复测命令](VALIDATION.md)
