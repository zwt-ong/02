# Forza Horizon 6 → Blender 车辆提取工具链

把 `ForzaHorizon6\media\Cars\*.zip` 里的整车（车身、内饰、发动机、刹车、轮毂、轮胎）解析成
Blender 场景，导出 `.blend` 与 `.glb`。全程**只读**游戏目录，所有产物写在
`C:\Users\Administrator\Desktop\FH6_Rip`。

![BMW M4](preview/BMW_M4_21.png)

---

## 1. 交付物

| 路径 | 内容 |
|---|---|
| `fh6_extract.py` | 解包 `media\Cars\<CAR>.zip`（只读源文件，输出到 `rips\`） |
| `fh6_modelbin.py` | `.modelbin`（Grub bundle）纯 Python 解析器，可单独用于统计/校验 |
| `fh6_build.py` | Blender 侧装配器：拼整车、建材质、放轮毂/轮胎/刹车、算离地高度、布光架相机 |
| `export_glb.py` | 去掉地面/灯光/相机后导出干净 GLB |
| `fh6_batch.py` | 批量：解包 → .blend → .glb → 写 `manifest.json` |
| `blend\` | 成品 `.blend`（含舞台，可直接开渲） |
| `glb\` | 成品 GLB（仅车辆几何 + 材质） |
| `rips\` | 解包后的原始资源（modelbin / carbin / manifest / swatchbin …） |
| `rips\_tires\` | 首次使用时自动解包的轮胎模板缓存 |
| `preview\` | 预览渲染 |

当前批次：**80 台**（AUD 23 / BMW 32 / MER 25），0 失败。
`.blend` 2.4 GB、`.glb` 0.7 GB、原始解包 5.3 GB。

---

## 2. 用法

```powershell
# 单台车
python fh6_extract.py BMW_M4_21
& "C:\Program Files\Blender Foundation\Blender 4.5\blender.exe" -b -P fh6_build.py -- `
    "...\rips\BMW_M4_21" "#1F4E9C" 0.337 0.275 "save=...\blend\BMW_M4_21.blend"

# 批量（全部奥迪 / 宝马 / 奔驰），--force 表示重建已有产物
python fh6_batch.py AUD_ BMW_ MER_ --force

# 只看有哪些车
python fh6_extract.py --list
```

`fh6_build.py` 参数：`<车目录> [车漆#RRGGBB] [胎半径m] [胎宽m] [key=value …]`

| key | 含义 |
|---|---|
| `tire=tire_sport` | 轮胎类型（`tire_semi_slick` / `tire_offRoad` / `tire_WET_c` …，见 3.5） |
| `aspect=0.35` | 扁平比，用于从胎规格反推轮辋半径 |
| `all_variants` | 保留 `_b` / `_race` / `WP` 改装变体（默认只取 `_a`） |
| `save=out.blend` | 无界面保存 `.blend` |

---

## 3. 格式逆向笔记

### 3.1 车辆包 `media\Cars\<CAR>.zip`

**没有加密**，只是"对齐膨胀 + 字段噪声"：

- 本地文件头 `PK\x03\x04` 标准，但 `extra field` 被填充到让**数据区起点对齐 4096**，
  所以每个条目的 `extra_len` 是变长的（118 … 4047）。
- 本地头的 `crc32`、中央目录里的 `offset` / `crc` 是无意义值，**不要用来定位数据**；
  顺序扫描 `PK\x03\x04`，`data_off = 30 + name_len + extra_len`。
- 压缩方式只有 `0`（stored）与 `8`（raw deflate，`zlib.decompressobj(-15)`）。
- 中央目录 `PK\x01\x02` 完整可走，文件名 / csize / usize 可信 → 用它取清单。

### 3.2 包内结构

```
<CAR>.zip
├─ <CAR>.carbin                 场景/装配描述
├─ <CAR>.avpins                 动画绑定点
├─ Manifest.xml                 每个 Model 的 LOD 掩码 + 其 Swatchbin / Material 列表
├─ Locators.xml                 挂点及 4x4 变换
├─ physicsdefinition.bin        物理参数
├─ materials\...\*.materialbin  材质实例
├─ Scene\<CAR>_skeleton.modelbin 整车骨骼（hubLF / controlArmLF / rotorLF_center / boneDoorLF …）
├─ Scene\Exterior\...\*.modelbin 车身零件
├─ Scene\Interior\...\*.modelbin 内饰零件
├─ Scene\_library\scene\...     共用件（卡钳、刹车盘、控制臂、轮毂）
└─ Textures\...\*.swatchbin     贴图（自定义容器，未解码）
```

**车身零件已经摆在整车坐标系里**（实测 bumperF `y∈[-2.29,-1.62]`、body `y∈[-1.04,2.38]`），
所以装配 = 直接合并，不需要读 carbin 矩阵。例外有三类：**轮毂/轮胎**（归一化模板）、
**刹车盘/卡钳/控制臂**（围绕原点建模，见 3.6）、**车身整体离地高度**（见 3.6）。

### 3.3 `.modelbin` = `Grub` bundle

```
Root (20 B)
  u32 tag = 0x47727562 'Grub' | u8 ver_major=1, u8 ver_minor=1
  u16 blobs_length(旧) | u32 data_address | u32 file_size | u32 blobs_length
Blob (24 B each)
  u32 tag | u8 vmajor | u8 vminor | u16 meta_count
  u32 meta_offset | u32 data_offset | u32 data_size | u32 skip
Metadata entry (8 B, 位于 meta_offset + i*8)
  u32 tag | u16 (version | size<<4) | u16 offset   ← offset 相对**本条 metadata 起点**
```

FH6 实测版本：`Skel 1.0 / Mrph 0.0 / MatI 1.0 / Mesh 1.12 / IndB 1.0 / VLay 1.1 /
VerB 1.1 / MBuf 1.1 / Modl 1.4`。

| tag | 含义 | 载荷 |
|---|---|---|
| `lekS` Skel | 骨骼 | `u16 count` + bone{`u32 len`+name, s16 parent, s16 child, s16 next, f32 m[16]} |
| `hprM` Mrph | 形变权重名 | 字符串表 |
| `ItaM` MatI | 材质槽 | metadata `Name`（原始字节串）/ `Id` |
| `hseM` Mesh | 网格实例 | 见 3.4 |
| `BdnI` IndB | 索引缓冲 | `u32 len, size, u16 stride, …, u32 format`，数据在 +0x10 |
| `yaLV` VLay | 顶点布局 | 语义名表 + D3D12 输入元素 |
| `BreV` VerB | 顶点缓冲 | metadata `Id` + `u32 len, size, u16 stride, …, u32 format` |
| `BufM` MBuf | 形变/蒙皮缓冲 | 同 VerB |
| `ldoM` Modl | 模型头 | `s16 meshes, buffers, layouts, materials; u16 lod_mask; u8 flags` |

### 3.4 Mesh 记录（v1.12）与顶点解码

```
[>=1.13] u32 skip
s16 material_id_lo ; [>=1.9] s16 material_id ; skip 8
s16 bone_index ; u16 lod_mask ; skip 2 ; u16 render_pass ; skip 1
[>=1.2] u8 skinning_count ; [>=1.10] u32 morph_count ; [>=1.3] skip 1
skip 3 ; s32 index_buffer_id ; skip 4
s32 start_index ; s32 base_vertex ; u32 index_count ; skip 4
[>=1.6] skip 8 ; [>=1.11] u32 len + 4*len
u32 vertex_layout_id ; u32 vb_count
  vb_count × { s32 buffer_id, s32 input_slot, s32 stride, s32 offset, [>=1.12] skip 4 }
[>=1.4] s32 morph_buffer_id, s32 skinning_buffer_id
u32 const_buffer_count (+ 4*count) ; [>=1.1] skip 4
[>=1.5] 5 × uv_transform { f32 a0,a1,b0,b1 }
[>=1.8] f32 scale[4] ; f32 translate[4]
```

| 语义 | slot | DXGI | 处理 |
|---|---|---|---|
| POSITION0 | 0 | 13 R16G16B16A16_SNORM | `xyz = snorm*scale + translate`，`w` 借给法线 X |
| NORMAL0 | 1 | 37 R16G16_SNORM | `n = (position.w, ny, nz)` |
| TEXCOORD0..4 | 1 | 35 R16G16_UNORM | 逐层套 `uv_transform`，`v = 1-v` |
| TANGENT0..2 | 1 | 24 R10G10B10A2_UNORM | 暂未使用 |
| COLOR0 | 1 | 28 R8G8B8A8_UNORM | 暂未使用 |

- 索引：`stride==4` → u32，否则 u16。
- 绕序：每三角面交换 (i1,i2)，左手系 → 右手系。
- 变换：`v' = v · M`（行向量），`M` 为骨骼链累乘。
- 坐标换算：`blender = (-x, -z, y)` → +X 左 / −Y 车头 / +Z 上，单位米。
- 过滤：`lod_mask & 1`（LOD0）、`render_pass & 0x10`（视觉通道）。

### 3.5 轮辋与轮胎（两个**独立**资源）

**轮辋**在车包里：`Scene\_library\scene\Wheels\<CAR>_wheelLF.modelbin`，只含
`rim / rim2 / rim3 / lip / lug / inner_rim / valve_* / wheel_badge*`，外加
`black`（轮辋内侧暗色桶壁，半径同为 0.14，**不是轮胎**）与 `blurLip / blurRim`（运动模糊副本，跳过）。
模板：**bead 半径 0.1397，宽度 1.0**。

**轮胎不在车包里**，是共享资源：`media\Cars\_library\scene\tires\<type>.zip`，内含
`tireL_<type>.modelbin` / `tireR_<type>.modelbin`（0.15–8 MB），覆盖
`sport / street / semi_slick / slick / rally / offRoad / WET / snow / drag` 及各品牌胎。
车辆 `Manifest.xml` 只列轮辋，轮胎由升级数据运行时选。模板：**外半径 0.225，bead 0.140，宽度 1.0**。

不能"整体按外径"缩放：模板 `bead/OD = 0.622`，真实 19 寸胎 `bead/OD ≈ 0.715`，
等比缩到外径会让胎唇落到 0.21 而轮辋是 0.241 → **轮辋戳穿胎壁**。故对轮胎做
**分段径向重映射**（bead → 轮辋半径，OD → 轮胎半径），等价于游戏内 morph：

```
r' = rim_r + (r - 0.140) * (tire_r - rim_r) / (0.225 - 0.140)
x' = x * tire_w
```

- 轮辋半径由胎规格反推：`rim_r = tire_r - tire_w * aspect`（默认 aspect 0.35）
- 轮胎 zip 首次使用时解包到 `rips\_tires\<type>\` 缓存
- 构建日志会打印 `wheels: rim_r=0.241 rim_parts=11 tire=tire_sport tire_parts=2`

### 3.6 装配基准：轮心高度与离地间隙

零件围绕**"占位轮胎"**建模：车身最低点（前唇/侧裙）在 `z ≈ -0.11`，轮心骨骼
`hubLF/LR/RF/RR` 在 `z ≈ 0.22`。游戏运行时由悬挂数据把车抬到真实离地高度；
静态重建必须自己做这一步，否则就是"车身整块坐在地上、轮胎陷进轮拱"。

```
轮心 z  = HUB_Z（骨骼，逐轮）        # 轮胎与轮拱同心，悬挂几何保持原样
整车抬升 = tire_r - mean(HUB_Z)      # 让真实轮胎最低点落在 z = 0
```

实测 M4：`HUB_Z = 0.222`、`tire_r = 0.337` → 抬升 0.115 m；抬升后侧裙 0.108、前唇 0.118、
轮胎 0.005，属原厂姿态。卡车（Unimog `HUB_Z = -0.108`、`tire_r = 0.44`）抬升 0.548 m，
自然变成卡车离地高度 —— 同一套规则对跑车与卡车都成立。

**刹车盘 / 卡钳 / 控制臂**属于另一类：它们围绕**原点**建模（运行时挂在自己的
`rotorXX_center` / `controlArm_LF` 骨骼上），原样合并就会平躺在 `z ≈ 0` 的地面上。
脚本按文件名里的 `LF/RF/LR/RR` 找到对应骨骼搬到轮心；刹车再向内缩 `0.45 × 胎宽`：

```
ZMIN skirtL 0.108 | body_a 0.108 | BMW_rotor 0.145 | BMW_caliper 0.173 | controlArm 0.237 | wheellf 0.005
```

骨骼缺失时回退为"轮心 = 胎半径、不抬升"，并在日志提示。

---

## 4. 已知限制 / 下一步

1. **材质是启发式**：按材质名（`carPaint` / `gls_*` / `chrome` / `metal_*` / `rubber` / `plastic` …）
   映射 Principled BSDF，车漆颜色由 CLI 指定。真实颜色/粗糙度在 `.materialbin` 的 shader
   参数里（`PaintColor`、`UniqueBaseColor` …），未解析。
2. **贴图未导入**：`.swatchbin` 是自定义容器（内嵌 TXCB），需单独解码成 DDS。
3. **改装变体**：`_b` / `_race` / `WP` 默认丢弃（与 `_a` 完全重叠会 z-fighting）。
4. **LOD 回退**：`trunkBay` / `hoodLiner` / `doorSill` / `interior_a` 无 LOD0，自动退到最低可用 LOD。
5. **规格是全局默认**：批次里所有车共用一组胎规格与胎型；前窄后宽的车、越野/赛车需要按车传参。
6. **没有蒙皮**：骨骼只用于静态变换，`.blend` 里没有 armature 绑定。

---

## 5. 只读约束

- 所有读取都是 `open(path, 'rb')`，没有任何写/删/改名落在
  `C:\SteamLibrary\steamapps\common\ForzaHorizon6` 内（已核对：`media\Cars` 最新修改时间仍是安装时间）。
- 产物仅供本地个人研究/渲染使用。
