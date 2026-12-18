# v1.0.3 验收

改为仅包含奶蛙头部的透明图标，使用定稿模型实机渲染的眼睛、嘴和头部轮廓。检查全部九种 ICO 尺寸，确认 Windows Shell 能从解压后的程序提取图标，窗口也加载了图标。半尺寸交互、底座移动和 61 帧回归均为退出码 0。下载包中的 Naiwa.exe 启动及退出正常，Defender 扫描未检出威胁。

## v1.0.2 验收

EXE 内嵌封面奶蛙图标，包含 16、20、24、32、40、48、64、128、256 像素的 ICO 资源。通过 Windows Shell 从解压后的 EXE 提取关联图标，并确认实际窗口类加载图标成功。底座移动、透明窗口、61 帧物理及渲染回归、睡眠与退出四组复测均为退出码 0。正式 ZIP 中只有 Naiwa.exe，Defender 定向扫描未检出威胁。

## v1.0.1 验收

重新构建后的 `Naiwa.exe` 通过八组 QA，包含模型校验、底座拖动、透明穿透、连续点按、24 组极限拖拽、静止休眠、六组窗口交互和 61 帧渲染检查。真实窗口回稳能量为 0，鼠标捕获释放，退出后窗口销毁。

正式 ZIP 解压后只包含 `Naiwa.exe`。双击对应的独立进程可打开透明主窗口和阴影，正常退出码为 0。Defender 定向扫描未检出威胁。

## v1.0.0 基线与复测方法

基线为支持左键拖底座的上一版。使用同一台 Windows x64 电脑和 Direct3D 11 硬件渲染对照，保持 4× MSAA、8,439 顶点、16,400 三角面和 420 × 420 主承载窗口。待机时模型的可见主体约 158 × 244 像素。

| 检查 | 实测输出 |
| --- | --- |
| 内嵌模型解析 | 13 项无效数据全部按预期拒绝，包括空数据、截断、非法索引、非有限坐标和非法骨骼数据 |
| PE 与恶意软件扫描 | x64，启用 ASLR 和 DEP。仅导入 Windows 系统 DLL。Microsoft Defender 签名 1.467.37.0，定向扫描退出码 0，未检出威胁 |
| 半尺寸与真实窗口 | 19 项断言通过，覆盖透明穿透、捕获打断、越界坐标、底座拖动、鼠标按钮冲突和松手释放 |
| 点按与拖拽 | 6 组点按频率、24 组极限拖动、6 组实机交互通过。实机最终能量 0、回看屏幕、已释放捕获并销毁窗口 |
| 拖底座开销 | 同一构建内 300 次移动，强制完整重绘 610.9 ms，仅移两层窗口 230.3 ms。两层的像素一致，坐标匹配 |
| 资源 | 48 次图层创建与销毁，USER 3 → 3，GDI 4 → 4。正式版空闲 1,150 ms 内记录到 0 ms CPU 时间，正常退出码 0 |
| 画面回归 | 61 帧的 Alpha 逐像素一致。模型、着色器、动作测点和待机顶点、法线缓冲一致。变化的 RGB 像素约 0.031%，低于两次基线运行间的 0.035% |

另将公开 ZIP 中的程序解压后连续点按 560 次。正式版的私有内存检查点为 99,778,560 → 99,696,640 B，USER 和 GDI 计数维持 6 和 4。进程句柄在正式版从 409 增到 412，在同一流程的基线中从 415 增到 418。两版变化相同，长期句柄趋势仍待观察。正式版还通过了底座拖动与正常退出复测。

扫描结果仅代表受检文件和当时病毒库。正式版未做 Authenticode 签名。公开 ZIP 解压后的可执行文件与受检文件的 SHA-256 一致。

### 复测

从仓库根目录运行。窗口测试向测试实例投递消息。帧和日志保存在 `frames`、`half` 和 `qa`。

```powershell
.\src\build.cmd /DQA
if ($LASTEXITCODE) { throw "QA build failed" }
New-Item -ItemType Directory -Force frames,half,qa | Out-Null
foreach ($mode in 'verify-assets','placement','half','tap-test','depth-test','sleep','windows','regression') {
    $test = Start-Process .\bin\Naiwa.exe -ArgumentList $mode -WorkingDirectory (Resolve-Path bin) -Wait -PassThru
    if ($test.ExitCode) { throw "$mode failed ($($test.ExitCode))" }
}
```

重新执行 `.\src\build.cmd` 会生成无测试入口的正式版。
