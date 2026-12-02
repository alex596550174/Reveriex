# PicoNano AI 看板黑白宠物

`pets.pbm` 是实际随固件嵌入的 1 位像素图，按原尺寸或整数倍查看。每格 56 × 56 像素，十列从左到右为待机、分析、编辑、测试、等待确认、本轮结束、错误、工作、读取、状态待更新。每个角色占两行，第一行为动作，第二行为休止。在线及演示中的同一状态会在两行之间循环。画布大小为 560 × 448，采用二进制 PBM P4 格式。

这套图为 PicoNano 参照下列角色重新绘制。DeepSeek 的 20 帧另按用户提供的正面参考图调整了脸型、眼部高光、长发及钟形裙摆。表中顺序与像素图从上至下相同。

| 客户端 | 角色外观参考 | 原参考作者 |
| --- | --- | --- |
| Codex | [Tiny CRT](https://codex-pets.net/#/pets/tiny-crt) | chochou |
| Antigravity | [Gemini Muse](https://codex-pets.net/#/pets/gemini-muse) | opask |
| Grok Build | [咕嘎](https://codex-pets.net/#/pets/guga) | CIRCUS |
| DeepSeek Harness | [Maid-DeepSeek-Whale](https://codex-pets.net/#/pets/maid-deepseek-whale) | DeaDumB |
