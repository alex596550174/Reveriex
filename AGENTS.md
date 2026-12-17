# Reveriex 维护规则

Reveriex 面向 Read Pico RDP-G01-W（ESP32-S3）。上游为 [PicoNano](https://github.com/windssea/pico_nano)，发布仓库为 [alex596550174/Reveriex](https://github.com/alex596550174/Reveriex)。参考仓库只读。启动子代理、刷机、构建发布包或对外发布均需当次明确授权。

## 版本与上游同步

- 每次固件更新都要递增版本号，包括本地测试版和小修复。沿用同一 PicoNano 基线时递增末位，如 `1.4.7-1.2` → `1.4.7-1.3`。编译前更新 [pn_brand.h](components/pn_core/include/pn_brand.h) 中的 `PN_PRODUCT_VERSION`。编译后核对镜像内版本、包名和校验清单。
- 从 [变更记录](docs/CHANGELOG.md) 确认各版本实际采用的 PicoNano 源码提交。同步时核对上游差异，保留 Reveriex 定制并记录新基线。README 的逐文件差异以对应版本的上游源码为准。
- 发布前用 `git remote -v` 核对推送地址和目标分支。发布说明记录 Reveriex 的改动，并链接 PicoNano 的版本历史。

## 构建与验证

- 参考 [构建文档](docs/BUILDING.md) 和 [安装文档](docs/INSTALLATION.md)。主机测试入口为 `tests/host/`。分别报告主机测试、固件构建、真机验证和用户验收结果。
- 修改排版时核对测量、分页、绘制和续读的一致性，检查 [分页缓存键](components/pn_reader/pn_page_index.c) 是否需要更新。保留书签和原文阅读位置。
- 刷机前核对目标设备、镜像摘要、实际分区表和启动槽，完成同机备份并校验。常规应用更新只写目标应用槽，保留另一槽、分区表、OTA 选择、NVS、配对、出厂 VCOM 和用户数据。写后回读核验，检查重启日志。
