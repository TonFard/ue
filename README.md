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

## 目录

```
Source/TheWalkingDead/
  Variant_Shooter/Weapons/    武器（ShooterWeapon 基类、Kar98kWeapon、Kar98kShellCasing）
  Variant_Shooter/AI/         NPC、StateTree 任务
  Variant_Horror/             恐怖变体
Content/
  Kar98kFP/                   Kar98k 手臂烘焙动画、预览关卡、武器蓝图、VFX 材质
  Variant_Shooter/            射击模板关卡与蓝图
  FirstPerson/                第一人称模板
  Weapons/ Characters/ LevelPrototyping/   模板资源
  ARC9/                       （不进仓库）转换后的 ARC9 资源
```

## 98K 是怎么接进来的

- 抓取/开火/装填在 `AKar98kWeapon`（`Source/TheWalkingDead/Variant_Shooter/Weapons/Kar98kWeapon.cpp`）
- 手臂动画是把原生 ARC9 viewmodel 动画烘焙到 Mannequin 骨架上的结果（`Content/Kar98kFP/Anims`）
- 枪挂到 `ik_hand_gun`，缩放 1.2796，与原生 ARC9 枪械动画同帧播放
- 拾取：`DT_WeaponData` 的 `Kar98k` 行 + `BP_Kar98kPickup`

## 已知待办

- 枪口焰 Niagara 系统（材质 `M_MuzzleFlash` 已就绪，系统未调完）
- 第三人称武器网格与持枪动画
- 只烘焙了 idle / cycle / reload 三个动作，冲刺、开镜、检视还没做
- ARC9 的 198 个 Lua 武器定义（伤害、配件、动画事件、音效表）尚未批量导入
