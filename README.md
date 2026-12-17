<table>
<tr>
<td valign="middle">

**Windows x64 · v1.0.0**

<h1>奶蛙<br>弹簧马</h1>

点一下就晃起来。拖动奶蛙或小马，弹簧会沿着鼠标的方向摆动，松手后慢慢回稳。

**[下载 Windows 版 ↓](https://github.com/AveryJenner/naiwa-home/releases/download/v1.0.0/NaiwaHome-Windows-x64.zip)**<br>
下载后解压，双击 <code>Milk.exe</code>。

</td>
<td align="center" valign="middle">
<img src="docs/milk.png" width="212" alt="黄奶蛙坐在蓝鞍的小黄马上，底部是黑色弹簧和底座">
</td>
</tr>
</table>

## 实机演示

下面是从实机录屏截出的点按、横拉、上提和松手回弹。

![奶蛙弹簧马实机 GIF，依次演示点按、横拉和上提，松手后回弹](docs/demo.gif)

[播放完整录屏（33 秒）](https://averyjenner.github.io/naiwa-home/#demo-title) · [打开 MP4](https://averyjenner.github.io/naiwa-home/demo.mp4) · [发布记录与 SHA-256](https://github.com/AveryJenner/naiwa-home/releases/tag/v1.0.0)

| 操作 | 效果 |
| --- | --- |
| 点按奶蛙或小马 | 给弹簧一个推力 |
| 拖拽奶蛙或小马 | 沿鼠标方向前后左右摆动，松手后回弹 |
| 左键拖底座 | 移动整个桌宠和阴影 |
| 右键点按桌宠 | 打开退出菜单 |
| 右键拖动桌宠 | 移动整个桌宠 |

模型、配色、骨骼权重和纹理图集打包在 `src/model.bin` 中。运行时使用 Direct3D 11，模型和阴影各自有透明窗口，空白处和阴影可穿透点击。

## 构建

安装 Visual Studio 2022 Build Tools 的 C++ 桌面开发组件和 Windows SDK。使用 PowerShell 在仓库根目录运行下列命令。生成的程序位于 `bin/Milk.exe`。

```powershell
.\src\build.cmd
```

[验收记录与复测命令](VALIDATION.md)
