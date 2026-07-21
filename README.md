# Cube World Beta 可视化外部修改器

这是一个面向 `Cube World Beta/Steam 2019 x64` 的 C++ 外部 Trainer 工程。界面使用 Dear ImGui + DirectX 11，内存访问只使用 Windows API，不向游戏注入 DLL。

当前本地目标版本：

- 游戏：Cube World Beta/Steam 2019 x64 的 `cubeworld.exe`
- SHA-256：`A3BBCB65D5AF5CEC2131C82977BEBBB9629E861B4132C4B53A75F07F1896F2F7`
- 已验证 `Game*` RVA：`0x551A80`
- 架构：x64

## 项目结构

```text
.
├─ CMakeLists.txt
├─ build_vs2022.bat
├─ config/
│  └─ signatures.json          # 版本签名和可恢复补丁说明
├─ include/
│  ├─ AppUI.h                  # 中文 ImGui 页面
│  ├─ GameLayout.h             # 远程结构与已验证字段布局
│  ├─ ItemDatabase.h           # 中文物品/实体名称数据库
│  ├─ Logger.h                 # 线程安全日志
│  ├─ PatchManager.h           # AOB 定位、校验、应用和恢复
│  ├─ ProcessMemory.h          # 进程附加与外部内存读写
│  ├─ SignatureScanner.h       # AOB 与 RIP 相对地址解析
│  ├─ TrainerConfig.h          # JSON 配置
│  └─ TrainerEngine.h          # 游戏功能和定时维护
└─ src/
   ├─ main.cpp                 # Win32 + DirectX 11 + ImGui 初始化
   └─ ...                      # 各模块实现
```

运行后还会创建：

- `cache/item_database.json`：由内置物品类型表和游戏目录中的 `dict_en.xml` 合并生成。
- `config/trainer.json`：用户功能、数值与热键配置。
- `logs/trainer.log`：扫描、写入、补丁和错误日志。

## 已实现功能

- 自动查找并附加 `cubeworld.exe`，也可点击按钮手动附加/分离。
- AOB 扫描 `Game*`，解析 RIP 相对地址，并与已验证 RVA 做双重校验。
- 多级指针链：`Game -> World -> local Creature`。
- HP、Mana、耐力、等级、经验、金币读取与设置。
- 当前玩家职业与专精可随时切换（战士、游侠、法师、盗贼）。
- 16 个标准玩家种族快速切换，并提供 `0~255` 高级实体种族 ID；写入后调用已验证的 Beta 外观生成器同步重建身体、头部和种族附件。
- 基于 Beta/Release `Appearance` 结构的模型装饰编辑器：
  - 扫描附近已加载 NPC、怪物、宠物等实体作为外观模板；
  - 可把来源的头、头发、手、脚、胸、尾、肩或翅膀模型拼接到玩家任意外观槽；
  - 模型 ID、缩放和 X/Y/Z 位置支持滑块与精确数值输入；
  - 支持实时预览、重新读取、单槽恢复和整套基线恢复。
- 锁血、锁蓝、无限耐力、无敌。
- 世界时间预设、固定时间、时间倍率和倒流。
- 方块坐标显示、绝对传送、步进快速移动、记录点和可绑定热键返回。
- 中文物品搜索、分类、详情预览、星级、材质和 modifier 编辑。
- 当前区域特殊物品定位：扫描 `WorldMap` 中真实的特殊地标，用游戏自身坐标区域解析器精确匹配当前 land，并可带安全偏移传送到地标附近正常领取。
- 背包现有槽位覆盖。
- 背包安全追加；分页满时调用目标进程自身的 UCRT 分配器扩容，避免跨堆释放。
- 11 个装备槽直接编辑。
- 可恢复的任意装备 AOB 补丁，以及装备区域自动同步。
- 背包特殊物品区域自动同步；只修改 Beta `category=24` 物品，不影响普通装备和材料。
- 无限箭矢/箭袋/消耗品堆叠。
- 当前加载实体的无仇恨处理和带半径限制的杀戮光环。
- 配置一键保存/加载、中文字体、错误保护和日志。

## 构建

要求：

- Windows 10/11 x64
- Visual Studio 2022，安装“使用 C++ 的桌面开发”
- CMake 3.22 或更高版本
- Git（CMake 首次配置会获取 Dear ImGui 与 nlohmann/json）

在“x64 Native Tools Command Prompt for VS 2022”中执行：

```bat
build_vs2022.bat
```

或手动执行：

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```

输出：

```text
build\Release\CubeWorld_Beta_Trainer.exe
```

DirectX 11、DXGI、DWM、Shell32 和 Windows API 都来自 Windows SDK，无需另外下载。Dear ImGui 和 nlohmann/json 由 CMake `FetchContent` 固定到指定版本。

## 使用

1. 先备份游戏的 `Save` 目录。
2. 启动修改器，可在设置中确认游戏目录。
3. 点击“启动游戏”，或自行启动 Cube World。
4. 进入角色存档后点击“附加进程”；启用自动附加时会每两秒查找一次。
5. 顶部显示“已验证 2019 x64 版本”后才会开放安全写入。
6. 修改物品时先预览，再选择背包/装备目标并确认。
7. 退出或分离时，代码补丁会自动恢复原始字节。

特殊物品定位使用流程：在游戏中打开一次地图，等待当前区域图标显示，
再在「物品与背包」页点击「扫描当前区域」。扫描结果已按玩家的
`Creature::current_region` 精确过滤；换区后旧结果会拒绝传送，需要重新扫描。

物品编辑器显示的是玩家熟悉的星级；2019 Beta 内部保存值为
`rarity = 星级 - 1`，例如 5 星会写成 `rarity = 4`。

默认不绑定任何热键。进入“设置与热键”，点击功能旁的按键按钮，再直接按下
键盘按键即可绑定；按 `Esc` 取消捕获，点击“清除”可解除绑定。捕获期间所有
Trainer 功能热键会暂时停用，避免用于绑定的按键同时触发功能。

## 安全边界与已知限制

- 工程只允许已验证签名的可执行文件进行写入。其他版本需要重新分析并添加独立 profile，不能只改 RVA 后强行使用。
- 直接把特殊物品结构写进背包不会自动补全游戏的世界发现/解锁状态，因此可能无法正常使用。建议用当前区域扫描传送后正常获取；特殊物品区域同步则用于已正常获取的物品。
- 背包分页满时，修改器会用一次性远程调用执行游戏已导入的
  `ucrtbase!malloc`，再事务式替换 `std::vector` 描述符。旧的小缓冲区会保留到
  游戏退出，避免仍持有旧元素指针的游戏线程产生悬空引用；系统会在进程退出时回收它。
- 固定时间会同时维护客户端 `Game::world` 与单人游戏权威的
  `Game::host.world`，避免只写客户端时间时被主机 tick 覆盖造成昼夜闪烁。
- 当前没有实现“在玩家面前生成掉落物”。该功能需要在游戏线程中调用交互/掉落逻辑，纯外部方式直接伪造 `std::list<Interaction>` 节点会造成分配器不匹配，不能作为稳定实现。
- NPC/怪物名称会从汉化词典自动提取，但词典没有稳定的实体 ID 映射；因此这些记录仅用于浏览检索，不提供不安全的实体生成。
- 无仇恨会改变当前加载实体的 hostility；实体刷新或换区后定时器会继续处理。
- 外观来源取自当前世界已经加载的实体；靠近目标 NPC、宠物或怪物后点击
  “刷新附近外观来源”。模型槽可以交叉拼接，但部分实体模型没有玩家骨骼或动画，
  极端 ID/缩放/位置可能产生异常外观，因此编辑页会保留进入页面时的恢复基线。
- Beta 结构中的头部与头发共用头部缩放/位置，尾巴与肩部共用一组未命名挂点位置；
  修改共享参数时两个部件会一起受影响。
- 仅建议在单人存档使用。工程不包含反作弊绕过。

## 数据与实现依据

结构字段依据 2019 x64 构建的公开 CWSDK/CWTCore/CubeMegaMod 结构资料，并在本地目标二进制上通过反汇编、特征码和写入回读重新核对。职业、种族和 `0xB0` 字节 `Appearance` 块均使用 Beta/Release 布局，不使用 Alpha 版 Creature 结构。物品类型表来自社区公开的数据挖掘结果；本工程只保存类型/子类型等事实数据和自行整理的中文名称。

## 可选实时验证工具

`tests/LiveValidation.cpp` 用于开发回归：它会验证职业、专精、种族外观重建与外观写入回读，
向第一页追加一把带唯一 modifier 的 5 星长剑，对左手装备槽执行写入/读回/恢复，
并在地图缓存可用时验证特殊地标扫描、带偏移传送后回原坐标、特殊物品区域同步及原物品恢复。
该工具默认不构建；仅应在已备份的单人存档中使用，运行时还必须显式传入
`<运行目录> --write-live-test`：

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCUBEWORLD_BUILD_LIVE_VALIDATION=ON
cmake --build build --config Release --parallel
```

第三方依赖遵循各自许可证：

- Dear ImGui：MIT
- nlohmann/json：MIT
