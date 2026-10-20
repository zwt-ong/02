# 02 · 夜行街区 NightBlock

Windows / Unreal Engine 5.8.3 C++ 游戏原型，项目 02，与项目 01 独立。

现有玩法包括街区探索、第一／第三人称、80 款车辆选择及街道车流、驾驶与漂移、可撞倒路灯、枪械射击，以及带蓄力、加塞、高低杆和自由球的中式八球小游戏。已导入 17 套人物和 5 种枪械。当前为单机原型；篮球场、足球场、机场提供外景探索，联机、完整球类比赛及飞机驾驶尚未实现。

![街区预览](Preview_City_street.png)

## 获取完整工程

需要先安装 Git、Git LFS、Unreal Engine 5.8.3，以及 Visual Studio 2022 的 C++ 游戏开发工具和 Windows SDK。模型、贴图和 Unreal 资产由 Git LFS 管理；下载网页上的源码 ZIP 不能代替完整的 LFS 获取流程。

```powershell
git lfs install
git clone https://github.com/zwt-ong/02.git NightBlock
cd NightBlock
git lfs pull
powershell -NoProfile -ExecutionPolicy Bypass -File .\Scripts\Project.ps1 -Action Build -EngineRoot "D:\Epic Games\UE_5.8"
powershell -NoProfile -ExecutionPolicy Bypass -File .\Scripts\Project.ps1 -Action Editor -EngineRoot "D:\Epic Games\UE_5.8"
```

按实际安装位置替换 `EngineRoot`。地图为 `Content/Maps/Prototype.umap`；现有地图与资源已包含在仓库，不必重新运行 Setup。部分素材制作和本机快速启动脚本使用原开发电脑的 D 盘路径，换电脑时需相应调整；常规构建和打开编辑器使用上面的 `Project.ps1`。

## 操作

| 场景 | 常用操作 |
| --- | --- |
| 步行 | WASD 移动，Shift 跑，空格跳，E 互动，V 切视角 |
| 城市 | F2 车库，F3 换人物，M 地图，H 操作提示 |
| 驾驶 | W 油门，S 刹车／倒车，A/D 转向，空格手刹／漂移，E 停车后下车 |
| 车速 | 滚轮调限速，Backspace 取消限速，C 定速巡航 |
| 射击 | 1–5 换枪，左键射击，右键瞄准，R 换弹，N 消音器，B 瞄具 |
| 台球 | 按住左键蓄力，松开出杆，2 秒到上限；I/K 高低杆，J/L 左右塞，Home 居中 |
| 台球练习 | T 杆法练习，N 重摆球堆，G 辅助线，自由球 WASD 调整、回车确认 |

## 仓库内容

- `Source`、`Config`、`Content`：C++ 源码、项目设置、地图与运行资产。
- `SourceArt`：模型源文件、转换结果、素材清单和校验信息。
- `Scripts`、`Tests`：导入、构建、打包和验证工具。
- `ThirdParty`：保留来源和许可的第三方街区生成模块；依赖目录不上传。
- `Resources`：项目图标等资源。

不包含引擎安装文件、缓存、日志、临时备份、编译产物或独立游戏安装包。这些文件仍保留在原电脑，可重新构建。私人仓库用于保存本项目；各素材的来源与使用范围见 [ThirdPartyNotices.md](ThirdPartyNotices.md)，上传并未改变原素材的授权范围。

详细操作和历史更新：[README_先看这里.md](README_先看这里.md)。已完成的检查和范围：[VERIFICATION.md](VERIFICATION.md)。
