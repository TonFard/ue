# TheWalkingDead (UE 5.9)

基于 UE 5.9 的射击项目，人物与武器来自 ARC9（CoD:MW2019）转换资源，武器系统在 `Variant_Shooter` 框架上。

## 首次打开

1. 装 **Unreal Engine 5.9**，以及 **Visual Studio 2022**（带 “使用 C++ 的游戏开发” 工作负载）。
2. 把 `Content/ARC9` 放到 `Content/ARC9`（见下一节，仓库里没有）。
3. 右键 `TheWalkingDead.uproject` → **Generate Visual Studio project files**，然后编译 `Development Editor`。
   或者直接用编辑器打开，它会提示编译模块。
4. 打开后默认地图是 `/Game/FirstPerson/Lvl_FirstPerson`；98K 在 `/Game/Variant_Shooter/Lvl_Shooter` 里测。

## ARC9 内容（不在仓库里）

`Content/ARC9` 约 **9.4 GB**，是从 CoD:MW2019 转换的模型/贴图/音效，**不能公开分发**，所以没进仓库，`.gitignore` 里也排除了。

同步方式：从当前这台开发机（或 `192.168.10.44` 上的 `E:\MyProject\TheWalkingDead`）把整个 `Content/ARC9` 目录拷到新机器的同名位置。局域网直接拷或移动硬盘都行。

## 已经接进游戏的两把枪

| 武器 | 类 | 弹匣 | 节奏 | 资源 |
|---|---|---|---|---|
| Kar98k | `BP_Kar98kWeapon`（+ 消音版） | 5 发 | 栓动，1.23 s | `/Game/Kar98kFP` |
| M1911 | `BP_M1911Weapon` | 7 发 | 450 RPM 半自动 | `/Game/ARC9Weapons/M1911` |

两把都用同一个 `AARC9Weapon` 基类（`Source/TheWalkingDead/Variant_Shooter/Weapons/ARC9Weapon.cpp`）：
枪挂 `ik_hand_gun`，第一人称换成手臂网格，手臂动画是 ARC9 viewmodel 动画烘焙到 Mannequin 的结果，枪本身播放原生 ARC9 动画。

差别在参数上：

| 参数 | Kar98k | M1911 |
|---|---|---|
| `rig_scale` | 1.2796 | 1.2499 |
| `cycle_time`（动作长度） | 1.2333 | 1.2333 |
| `fire_lock_time`（多久能再开火） | -1（整段播完） | 0.1333 |
| `reload_time` | 3.9 | 1.9 |
| `eject_time` | 0.45 | 0.03 |

`rig_scale` 是按每把枪的 ARC9 手臂长度算出来的，换枪必须重算，不能套用。

## ARC9 武器数据

`SourceData/ARC9/arc9_weapons.{json,csv}` 是从 ARC9 的 198 个 Lua 里抽出来的 **87 把武器**的核心数值
（伤害、射程、RPM、弹匣、后坐力、散布、开火模式、VM/WM 模型路径）。

重新生成：

```
python -I Tools/arc9_lua_import.py <项目>/assets/ARC9/lua/weapons SourceData/ARC9
```

CSV 的列和 `arc9_weapons.json` 的字段一一对应，可以直接喂给 DataTable 或读取脚本。
射程字段 `RangeMin_M` / `RangeMax_M` 已经换算成米（Lua 里是 `22 / ARC9.HUToM`，1 HU = 1 英寸）。

没抽的东西：想抽配件表（`arc9/common/attachments_bulk/*.lua`）、动画事件帧（`SWEP.Animations`）、
音效分层（`SWEP.ShootSound*` / `HideBones`）都还在 Lua 里，脚本只做了武器主表这一层。
Kar98k 的 Lua 不在这个包里（只有 AX-50 / HDR / Rytec / SVD 四把狙），所以表里没有它。

## 目录

```
Source/TheWalkingDead/
  Variant_Shooter/Weapons/    武器（ShooterWeapon 基类、ARC9Weapon 通用 ARC9 武器、ARC9ShellCasing）
  Variant_Shooter/AI/         NPC、StateTree 任务
  Variant_Horror/             恐怖变体
Content/
  Kar98kFP/                   Kar98k 手臂烘焙动画、预览关卡、武器蓝图、VFX 材质
  ARC9Weapons/M1911/          M1911 手臂烘焙动画、武器/弹壳/弹丸/拾取蓝图
  Variant_Shooter/            射击模板关卡与蓝图
  FirstPerson/                第一人称模板
  Weapons/ Characters/ LevelPrototyping/   模板资源
  ARC9/                       （不进仓库）转换后的 ARC9 资源
```

## 98K / M1911 是怎么接进来的

- 抓取/开火/装填在 `AARC9Weapon`
- 手臂动画是把原生 ARC9 viewmodel 动画烘焙到 Mannequin 骨架上的结果（`Content/Kar98kFP/Anims`、`Content/ARC9Weapons/M1911/Anims`）
- 枪挂到 `ik_hand_gun`，与原生 ARC9 枪械动画同帧播放
- 拾取：`DT_WeaponData` 的 `Kar98k` / `M1911` 行 + 对应的 `BP_*Pickup`，都摆在 Lvl_Shooter 出生点旁边
- 烘焙工具：`C:\share\Kar98k_UE`（`fp_export.py` → `fp_bake.py` → `fp_write_anims.py`），换枪只改模型路径和动作名

## 枪口焰

`/Game/Kar98kFP/VFX/NS_Kar98k_MuzzleFlash`，挂在三把武器蓝图的 `muzzle_flash_system` 上（98K、消音 98K、M1911）。
开火时由 `AARC9Weapon::PlayShotFx` 生成，挂在枪骨骼 `tag_flash` 上，寿命 0.04–0.09 s、3 个粒子、20 cm 左右。
消音版不出枪口焰（代码里 `bSuppressed` 时跳过），要加消音器自己的小火苗就单独给消音版换系统。

## 已知待办

- 第三人称武器网格与持枪动画
- 只烘焙了 idle / cycle / reload 三个动作，冲刺、开镜、检视还没做
- ARC9 配件表 / 动画事件帧 / 音效分层还没从 Lua 里抽（武器主表已经抽好，见上一节）
