# NightBlock 已迁移至 D 盘

迁移完成日期：2026-10-18。

## 新位置

- 整个游戏工作区：D:\GameDev\NightBlockWorkspace
- UE 工程：D:\GameDev\NightBlockWorkspace\outputs\NightBlock\NightBlock.uproject
- 模型和贴图：D:\GameDev\NightBlockWorkspace\outputs\NightBlock_3D_Assets
- 源码包及模型包：D:\GameDev\NightBlockWorkspace\outputs
- 开发脚本、模型生成和测试材料：D:\GameDev\NightBlockWorkspace\work
- Unreal 本机缓存、日志、配置和临时着色器：D:\GameDev\UnrealCache
- 后续 UBA 构建加速存储：D:\GameDev\UnrealCache\UBA
- Unreal 引擎本身原来已经安装于 D:\Epic Games\UE_5.8。

## 项目 02 与旧路径

项目 02 的旧工程地址保留了 Windows 目录联接，实际目标是上面的 D 盘工程。因此既有项目入口和工程内链接可以继续使用。旧的 C 盘工作区只剩兼容目录入口，已经没有实体文件或迁移备份。

资源管理器沿旧入口查看属性时可能显示目标文件的总大小，这不是在 C 盘又存了一份。后续工程编译产物和 Unreal 缓存也会落在 D 盘。

两个 ZIP 包已在 D 盘 outputs 目录，原 C 盘 ZIP 副本已移除。

## 校验与运行验证

- 所有迁移文件都在移除 C 盘原副本前核对了文件长度与 SHA256；校验清单保存在 D:\GameDev\MigrationLogs\NightBlock_20261018_000523。
- 已从 D 盘真实路径完整编译 NightBlockEditor：Succeeded。
- 已从 D 盘运行台球测试：PASS，1490 项检查。
- 已从 D 盘启动 Prototype 游戏并通过击球、加塞归零、固定镜头、独立观察和起身/回杆的运行检查。
- UBT 日志确认 UBA RootDir 为 D:\GameDev\UnrealCache\UBA。
- 引擎运行验证记录：Saved\QA\migration-runtime-results.txt。

Visual Studio/MSVC 和 Windows SDK 是共享的系统安装组件，保持原安装位置。本次没有直接搬动它们的安装目录。