# Reveriex

Reveriex 是一款为小纸阅读器 Read Pico 打造的开源固件，基于 PicoNano 深度定制，尤其注重中文排版、阅读体验与界面美感。

**当前版本 1.4.7-1.2**，基于 PicoNano 1.4.7。

[下载固件](https://github.com/alex596550174/Reveriex/releases) · [更新日志](docs/CHANGELOG.md) · [安装扩展字体](#安装扩展补字库) · [自行编译](docs/BUILDING.md)

## 选择 Reveriex 的理由

### 继承 PicoNano 的丰富功能

感谢 [PicoNano](https://github.com/windssea/pico_nano) 提供的优秀基础。Reveriex 保留了它丰富的阅读功能和高度自由的个性化设置。

- **多种阅读方式**：支持 TXT、EPUB、横屏、竖屏、双栏阅读和中文竖排。
- **个性化书架**：支持封面、列表、书脊等多种展示方式，还可以用真实封面纹理装饰书脊。
- **便捷的书籍管理**：支持无线传书、USB 传输、书籍搜索、收藏和阅读进度管理。
- **实用的阅读工具**：支持书签、摘录、词典查询、阅读统计、自动翻页和蓝牙翻页器。
- **丰富的自定义选项**：从阅读版式到锁屏壁纸、状态栏和按键功能，都可以按自己的习惯调整。

更多功能请参阅 [PicoNano 上游项目](https://github.com/windssea/pico_nano) 及其[更新日志](https://github.com/windssea/pico_nano/blob/main/docs/CHANGELOG.md)。

在此基础上，Reveriex 进一步做了以下改进。

### 更接近纸质书的中文排版

遵循 W3C《[中文排版需求（CLReq）](https://www.w3.org/TR/clreq/)》中的排版原则，针对中文阅读习惯优化排版细节。

- **标点避头尾**：避免逗号、句号出现在行首，或左引号、左括号孤零零地留在行尾。
- **标点挤压与悬挂**：合理压缩连续标点之间的空白，允许部分标点适当伸出行尾，让版面更加整齐。
- **跨页对齐**：相邻页面的正文保持在相同的行线上，减少翻页时文字上下跳动。
- **更自然的段落**：默认首行缩进两字，行距 1.6，段距为零。段距可在 0–5 行之间自由调整，并支持为单本书单独设置。

### 更耐看的字体，更少的缺字

系统界面与阅读正文默认采用**寒蝉端黑宋**，搭配 **Noto Serif** 西文字体，兼具黑体的清晰与宋体的书卷气。

固件内置 **7,201 个汉字**，覆盖《通用规范汉字表》的 6,727 字（83%），其中一级常用字覆盖率达 **100%**，一、二级合计覆盖率达 **97.63%**。完整覆盖 GB 2312 的 6,763 个汉字（100%），另涵盖 GBK 的 7,188 字（34.39%）、Big5 的 4,713 字（36.08%）、常用西文字母 242 个（100%）及日语假名 169 个（96.02%），完全能够满足大部分简体中文书籍的阅读需求。

经常阅读繁体中文、日文、古籍，或遇到生僻字显示为方框的读者，可以安装额外的扩展字库。安装后支持 **29,835 个汉字，完整覆盖《通用规范汉字表》、GBK 和 Big5 汉字集**。系统会自动补齐缺少的字形，无需更换主字体。

**[下载并安装扩展字库（Windows / macOS）](#安装扩展补字库)**

### 更完善的 EPUB 阅读体验

- **保留原书特色**：改善对书内字体、标题、插图、表格和特殊段落的支持。
- **自由选择排版**：既可以保留原书样式，也可以采用自己喜欢的统一阅读版式。
- **更好用的脚注**：点击即可查看，支持长注释分页、全屏阅读、图片放大和多层注释跳转。
- **更合理的分页**：改善段落截断、页尾大片留白、图片位置异常等问题。

### 更流畅的翻页体验

- **水波纹翻页**：文字随波纹自然切换，向前和向后翻页时，波纹方向也随之改变。
- **提前准备下一页**：利用阅读时的空闲时间完成下一页的排版和绘制，缩短翻页等待。
- **兼顾速度与清晰度**：首页采用快速刷新，阅读时可自由选择刷新效果，并定期清除残影。

### 更简洁的界面

- 精简开机画面、首页插画、阅读背景和章首装饰。
- 减少不必要的加载画面，让页面切换更加直接。
- 为没有封面的书籍设计简洁的文字封面。
- 统一系统界面、阅读页面与无线传书页面的视觉风格。

### 更省心的日常使用

- **无线连接优化**：改善 Wi-Fi 连接、断线重连和传书中断后的恢复体验。
- **USB 连接优化**：缩短电脑识别 TF 卡的等待时间，改善文件读取体验。
- **每日自动校时**：自动连接已保存的 Wi-Fi 校准时间。

## 安装扩展补字库

刷完固件后，如需显示更多生僻字，可将寒蝉端黑宋扩展字体单独复制到 TF 卡。它只包含补充字形，阅读时继续使用原来的主字体。已有的 `ChillDuanHeiSong-Full.ttf` 可以保留。

1. [下载扩展字体包](https://github.com/alex596550174/Reveriex/raw/refs/heads/main/assets/fonts/ChillDuanHeiSong-Ext.tar.xz)。解压 `ChillDuanHeiSong-Ext.tar.xz`，取出 `ChillDuanHeiSong-Ext.otf`（14,471,076 字节）。macOS 可双击解压。Windows 可在下载目录打开 PowerShell，运行 `tar -xf .\ChillDuanHeiSong-Ext.tar.xz`。也可直接使用下方脚本，自动解压并复制。
2. 用数据线连接阅读器，进入 USB 存储模式，或关机后用读卡器连接 TF 卡。确认盘内有自己的书籍或 `piconano` 目录。
3. 从 TF 卡根目录打开 `piconano`，再打开 `fonts`，缺少的文件夹可手动创建。只把解压出的 `.otf` 文件复制进去。下表以盘符 `E:` 和卷名 `PICO` 为例。

| 系统 | 最终文件位置 |
| --- | --- |
| Windows 文件资源管理器 | `E:\piconano\fonts\ChillDuanHeiSong-Ext.otf` |
| macOS 访达 | `/Volumes/PICO/piconano/fonts/ChillDuanHeiSong-Ext.otf` |

复制完成后，安全弹出 TF 卡，退出 USB 存储模式或将卡装回阅读器。重新挂载后系统自动补字。重新打开书籍，检查之前显示为方框的字。

### 用脚本安装和校验

已安装 Python 3.9 或更高版本的用户也可以用脚本完成第 3 步。[下载安装脚本](https://github.com/alex596550174/Reveriex/raw/refs/heads/main/tools/install_reveriex_font.py)，与下载的 `.tar.xz` 压缩包或已解压的 `.otf` 字体放在同一文件夹，在该文件夹打开终端。把示例盘符或卷名换成实际值。下载了完整仓库的用户可以直接在 `tools` 目录运行以下命令。

**Windows PowerShell**

```powershell
py -3 .\install_reveriex_font.py E:\
```

**macOS 终端**

```sh
python3 ./install_reveriex_font.py "/Volumes/PICO"
```

脚本只接收 TF 卡根目录。它会创建所需目录并校验 SHA-256。若同名文件已存在且校验通过，会跳过复制。若校验失败，先备份并移走旧文件，确认下载完整后重试。看到“校验通过”后安全弹出并重新挂载。

## 鸣谢

感谢小纸阅读器与开源社区的作者和维护者。以下汇总现行文档、历史归档及来源清单中记录的参考项目；实际复用代码、资源与设计参考分别注明。

### 硬件来源与阅读器参考

| 项目 | 本项目中的来源或参考内容 |
| --- | --- |
| [windssea/pico_nano](https://github.com/windssea/pico_nano) | 本仓库的固件、PC 模拟器、工具和文档基线。 |
| [flowflic/ThingsOS](https://github.com/flowflic/ThingsOS) | Read Pico 的条带翻页刷新实现。行距策略亦参考 ThingsOS。 |
| [MindReset/read_pico_firmware](https://github.com/MindReset/read_pico_firmware) | 小纸阅读器官方固件；板级支持、PMU、触控、传感器和屏幕波形等复用来源，固定提交及逐文件摘要见[来源清单](LICENSES/reference-manifest.json)。 |
| [wegooo-cell/read-pico-reader](https://github.com/wegooo-cell/read-pico-reader) | 阅读交互、翻页刷新、预排与预绘制、传书及系统调度的源码分析参考。 |
| [yiifanrecyclable/PicoReader-ifEdition](https://github.com/yiifanrecyclable/PicoReader-ifEdition) | 全页刷新、局部输入反馈及周期维护策略参考。 |
| [chinoryunqin/RickyOS](https://github.com/chinoryunqin/RickyOS) | 字体缓存、内存预算和章节持久模型的源码分析参考。 |
| [CloudZao/Metalio-E-INK4](https://github.com/CloudZao/Metalio-E-INK4) | 字形与页面预热、后台解析及输入反馈的设计参考。 |
| [446599/whiteos](https://github.com/446599/whiteos) | 产品展示与交互设计参考。 |

参考内容的固定提交、采纳范围和取舍见[阅读响应记录](docs/archive/2026-10-14/READING_RESPONSE_PLAN.md)及[来源与决策](docs/archive/2026-10-14/SOURCES_AND_DECISIONS.md)。设计参考不表示整套固件移植或代码复用，也不表示相关项目对PicoNano的背书。

### 开源组件、协议与资源

| 项目 | 用途与来源 |
| --- | --- |
| [ESP-IDF](https://github.com/espressif/esp-idf) | ESP32-S3固件平台，以及随SDK提供的[FreeRTOS](https://www.freertos.org/)、[FatFs](https://elm-chan.org/fsw/ff/)、[lwIP](https://savannah.nongnu.org/projects/lwip/)和[Mbed TLS](https://github.com/Mbed-TLS/mbedtls)等组件。 |
| [epdiy](https://github.com/vroland/epdiy) | 并行墨水屏驱动；当前裁剪fork经官方参考固件引入，差异及LGPL声明见[组件说明](components/epdiy/README.md)。 |
| [FreeType](https://freetype.org/) | 字体解析与光栅化，采用FTL；[固定来源](LICENSES/freetype-manifest.json)。 |
| [LittleFS](https://github.com/littlefs-project/littlefs) / [esp_littlefs](https://github.com/joltwallet/esp_littlefs) | 内部存储文件系统与ESP-IDF适配；[固定来源](LICENSES/littlefs-manifest.json)。 |
| [zlib](https://zlib.net/) / [Expat](https://github.com/libexpat/libexpat) | 压缩资源解码与XML解析；[zlib清单](LICENSES/zlib-manifest.json)、[Expat清单](LICENSES/expat-manifest.json)。 |
| [libspng](https://github.com/randy408/libspng) / [libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo) | PNG/JPEG图像解码；[PNG来源](LICENSES/spng-manifest.json)、[JPEG来源](LICENSES/jpeg-manifest.json)。 |
| [cJSON](https://github.com/DaveGamble/cJSON) / [Nayuki QR-Code-generator](https://github.com/nayuki/QR-Code-generator) | JSON解析与二维码生成；[JSON来源](LICENSES/cjson-manifest.json)、[QR来源](LICENSES/qr-manifest.json)。 |
| [TinyUSB](https://github.com/hathach/tinyusb) / [esp_tinyusb](https://components.espressif.com/components/espressif/esp_tinyusb) | USB设备栈与ESP-IDF适配；[组件与许可清单](LICENSES/usb-manifest.json)。 |
| [esptool](https://github.com/espressif/esptool) / [esptool-js](https://github.com/espressif/esptool-js) / [pako](https://github.com/nodeca/pako) | USB安装工具、网页串口安装及其随包解压依赖；[网页工具来源](LICENSES/esptool-js-manifest.json)。 |
| [ZXing载荷说明](https://github.com/zxing/zxing/wiki/Barcode-Contents) | Wi-Fi二维码内容格式参考。 |
| [lunar-javascript](https://github.com/6tail/lunar-javascript) | 离线中式黄历数据的生成来源；[固定提交与MIT许可](LICENSES/calendar-manifest.json)。 |
| [Noto Sans SC / Google Fonts](https://github.com/google/fonts/tree/main/ofl/notosanssc) | 内置中文与应急字库的OFL源字体；[UI字库清单](LICENSES/ui-font-manifest.json)、[正文字库清单](LICENSES/reading-font-manifest.json)。 |
| [寒蝉端黑宋](https://github.com/Warren2060/ChillDuanHeiSong) | Reveriex 系统和正文默认字体，见[字库清单](assets/fonts/reverie-default.json)与 [SIL OFL 1.1 许可](assets/fonts/CHILLDUANHEISONG-OFL.txt)。 |
| Noto Serif Medium | [字体信息](LICENSES/latin-font-manifest.json) · [OFL 许可](assets/fonts/NOTOSERIF-OFL.txt) |
| [ECDICT](https://github.com/skywind3000/ECDICT) / [chinese-xinhua](https://github.com/pwxcoo/chinese-xinhua) / [CC-CEDICT](https://www.mdbg.net/chinese/dictionary?page=cc-cedict) | 网页刷机页可选开源 StarDict 离线词典数据（MIT / MIT / CC BY-SA 4.0）；原许可分别见 [ECDICT](LICENSES/ECDICT-LICENSE.txt)、[chinese-xinhua](LICENSES/chinese-xinhua-LICENSE.txt)、[CC-CEDICT](LICENSES/CC-CEDICT-LICENSE.txt)。 |
| [SDL2](https://github.com/libsdl-org/SDL/tree/SDL2) / [fontTools](https://github.com/fonttools/fonttools) | PC模拟器显示与字体资源生成工具。 |

### 资料、工具与历史选型参考

- [ESP工具链资料](https://github.com/espressif/esp-toolchain-docs)、[QEMU](https://www.qemu.org/)、[esp-emulator](https://github.com/espressif/esp-emulator)、[Wokwi](https://docs.wokwi.com/getting-started/supported-hardware)：芯片仿真与开发环境评估资料。
- [MuPDF](https://mupdf.com/releases)、[LVGL](https://lvgl.io/)：历史引擎或UI框架选型参考；当前固件未集成。 [calibre](https://manual.calibre-ebook.com/en/conversion.html#pdf-conversion)：外部书籍转换资料，不捆绑进入固件。
- [stb](https://github.com/nothings/stb)：历史图像工具及来源保留约束中提及的项目；当前PNG/JPEG解码采用上述libspng与libjpeg-turbo。
- [W3C EPUB](https://www.w3.org/TR/epub-33/)与[CSS](https://www.w3.org/TR/css-cascade/)、[NIST SHA-256规范](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.180-4.pdf)、[GNU Binutils链接器资料](https://sourceware.org/binutils/docs/ld/Options.html)：格式、摘要和链接机制的规范依据。
- [CMake](https://cmake.org/)、[Ninja](https://ninja-build.org/)、[Python](https://www.python.org/)、[Node.js](https://nodejs.org/)、[Docker](https://www.docker.com/)：构建、资源生成和回归环境工具。

各项目版权、原许可证和固定来源保持不变，以上鸣谢不替代[LICENSES](LICENSES)及组件内的许可声明。
