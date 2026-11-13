# ShopSystem_UE

独立的 Unreal Engine 5.8 商店与背包 Demo 插件。

## 内容

- Blueprint 版本
- Native C++ 版本
- 共用 UMG 界面、贴图、音频和 Demo 地图
- 购买、出售、堆叠、分类筛选、拖拽换位和一键整理
- 24 格背包，6 列 4 行

压缩包：`AstroInventory_UE5.8.7z.*`

## 解压

将所有分卷放在同一个目录，从 `AstroInventory_UE5.8.7z.001` 开始解压。
解压密码请使用购买后获得的密码。

## 使用

1. 将解压出的 `AstroInventory` 文件夹复制到目标 UE 工程的 `Plugins` 目录。
2. 使用 Unreal Engine 5.8 打开工程。
3. 使用 C++ 版本时，需要 Visual Studio 2022 的 Game development with C++ 工作负载。
4. 打开地图 `/AstroInventory/Demo/Maps/L_InventoryDemo`。
5. 选中 `BP_InventoryDemoController`，在 Details 面板的 `Astro Inventory -> Implementation` 中选择 `Blueprint` 或 `Native C++`。
6. 点击运行。

这是独立插件交付，不包含完整 UE 工程和 `.uproject` 文件。
