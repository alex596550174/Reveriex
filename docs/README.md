# Reveriex 文档入口

上游历史资料见[归档](archive/2026-10-14/README.md)。

| 文档 | 内容及维护边界 |
| --- | --- |
| [HARDWARE](HARDWARE.md) | 板型、芯片、屏幕、传感器、电源、时钟、分区、内存与硬件安全约束 |
| [ARCHITECTURE](ARCHITECTURE.md) | 当前真实模块、所有权、阅读/字体/缓存、刷新、持久化、传书、锁屏、对时及关键实现理由 |
| [UI 设计与验收](UI.md) | 页面路径、操作与返回、电子纸组件规则、验收分级及[本版实查](UI.md#本版实查) |
| [DEVELOPMENT_PLAN](DEVELOPMENT_PLAN.md) | 系统级代码审查结论、已修问题、开书/翻页/快刷优化顺序、阶段出口和验收 |
| [BUILDING](BUILDING.md) | 已存在的工具命令、环境、模拟器、测试分层和测量方法 |
| [INSTALLATION](INSTALLATION.md) | 网页/异机升级步骤、写入边界、复位原因、发布流程及故障处理 |
| [SD_CARD_LAYOUT](SD_CARD_LAYOUT.md) | TF 资源路径和全部导入通道必须遵守的安装契约 |
| [CHANGELOG](CHANGELOG.md) | 简短变化记录；详细方案写架构或开发指南 |
| [READING_DEVICE_TEST_REPORT](READING_DEVICE_TEST_REPORT.md) | 最新续读/启动结构缓存真机对照、缺失/损坏/重启回退，以及历史连续翻页失败证据与验证边界 |

## 版本与验证

[产品头文件](../components/pn_core/include/pn_brand.h)定义当前品牌与版本。[变更记录](CHANGELOG.md)列出本分支的验证范围。上游的[实机记录](../releases/hardware-verification.json)只适用于对应镜像。

## 以后如何维护

硬件数值与资源限制只在硬件文档维护；已落地行为、数据格式、错误边界和源码入口写架构；未实现需求、风险和方案写开发指南。目录契约与开发/刷机操作保持独立，避免将安全规则埋入历史。每次变化只在 CHANGELOG 记短条目。

新增功能优先补充现行文档相应章节。只有确实需要独立长期规范时才新增文件并在本页登记。原始分析、构建输出、测量数据、截图、参考源码快照和临时审查放在被忽略的 `build-dev/` 或 `docs/local/`；许可证/vendor 文档及既有发布包保持原位。本机私人样本不得纳入公开归档。
