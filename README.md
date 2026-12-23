# CS2 NX · v0.1.0 Preview

Nintendo Switch 上的实验性 CatSystem2 兼容运行时。包含 CST 解释器、明文 KIF 资源读取、HG-3 解码、图层合成、OGG 播放和按游戏隔离的存档。项目与原厂无关联。

**[下载预览版](https://github.com/postskt/cs2-nx/releases/tag/v0.1.0)** · 选择 CS2-NX-v0.1.0.zip，GitHub 自动生成的 Source code 不含 NRO 或字体。

## 先运行自制示例

1. 将压缩包里的 `switch/` 和 `cs2-nx/` 放在 SD 卡根目录。模拟器使用虚拟 SD 卡。已有安装请先备份，覆盖 active.txt 会切回示例。
2. 运行 `switch/cs2-nx/cs2.nro`，选 Start / Continue，按 A 阅读四页自制对白。
3. 第二页按 L，下一页按 ZL，确认回到第二页。按减号回菜单，加号退出。

| 按键 | 通用模式 |
| --- | --- |
| 上下 / A | 菜单选择与确认 |
| A / B | 前进 / 回看最近对白 |
| L / ZL | 保存 / 读取当前游戏的快速存档 |
| R | 按住快进 |
| − / + | 菜单 / 退出 |

通用模式使用内置菜单和单个快速存档。切换字号后按 Start / Continue 返回。示例使用英文对白，不需要原版游戏或系统字体文件。

## 接入自己的游戏

使用 Python 3.10 或更新版本。仅处理可信、获授权的明文输入。请将源文件放在独立目录，工具会复制文件，预留足够空间。以下示例假设 SD 卡是 D 盘。

```powershell
python profile_tool.py D:/ mygame --source C:/games/plain
python profile_tool.py D:/ other --source C:/games/other --entry intro.cst --script update01.int --script scene.int --font C:/fonts/local.ttf
```

- ID 只接受小写英文字母、数字、下划线和连字符。工具拒绝覆盖已有目录，成功后才切换 active.txt。重新切换时将 `cs2-nx/active.txt` 写成一行目标 ID（ASCII），重启 NRO。无需重新编译。
- 从源目录顶层导入 .int、.hg3、.png、.ogg、.lpb。归档名用 ASCII 字母数字、下划线和连字符。仅支持明文 KIF、64 字节名称、72 字节目录项。脚本为 zlib 压缩 CatScene。默认入口 start.cst，默认优先查找按文件名逆序的 update*.int，再查 scene.int。多个 --script 从左到右优先。松散素材优先于归档。
- `games/<id>/` 位于 SD 卡的 cs2-nx 下。entry.txt 指定入口，scripts.txt 和 mounts.txt 分别指定脚本与素材搜索顺序，每行一个文件名。save.bin、ui.cfg 与 collection*.bin 只在该目录读写。备份时保留整个目录。
- 新游戏默认复制示例中的 Noto Sans JP。缺字时用 --font 指定自己的 TTF/TTC。仅从源码安装时请提供字体，部分模拟器缺少系统字体。默认文本编码 CP932。私有汉化字体映射需要单独适配。
- `fex sel` 可使用游戏目录下的 CP932 choices.txt，每行写表单名、整数返回值、显示文本，用空格分隔。缺少匹配表单会停止推进。请勿随意填写分支返回值。
- 兼容旧目录时移走 active.txt，程序回退到 sdmc:/cs2-v4/。专用 UI 所需的布局、角色索引与原始素材不随本项目分发。

## 兼容边界

这是开发预览。已测试自制示例在 Ryujinx 上推进、主机端读档及补丁优先级。尚未在 Switch 真机或多款完整商业游戏上验收。脚本读取器不会处理加密归档。CST 指令覆盖有限，通用 FES 执行器、完整 E-mote 和视频播放仍未完成。部分指令可能被忽略。引擎保留特定游戏的可选兼容代码和开发探针。不要导入陌生来源的存档、探针或资产。报告问题时提供版本、入口、复现步骤，分享日志前请删除私人信息，勿上传商业素材。

## 构建和回归

使用 devkitPro MSYS2，安装 devkitA64、libnx、Switch application 模板、uam、deko3d 以及 build.sh 中列出的 Switch portlibs（SDL2、SDL2_mixer、FreeType、HarfBuzz、libpng、Vorbis 等）。默认路径 /opt/devkitpro。

```sh
bash build.sh
python test.py
python profile_tool.py ./sd demo --font ./local.ttf
```

构建生成 cs2.nro。主机测试需要 GCC 和 zlib，在临时目录验证脚本、补丁、存档恢复和配置隔离。调整静态库后可用同一构建脚本重新链接。发布包附有 mpg123 1.31.3 对应上游源码。

## 来源与许可

- Kirikiri 派生播放器及其修改沿用 [上游条款](source/UPSTREAM-LICENSE.txt)。GLM 见 [GLM-LICENSE](source/GLM-LICENSE.txt)。本仓库公开对应源代码。其他代码除另有声明外保留权利。
- 参考 [GARbro](https://github.com/morkt/GARbro) 和 [FreeMote](https://github.com/UlyssesWu/FreeMote) 的公开格式资料。
- [Noto Sans JP](https://github.com/google/fonts/tree/main/ofl/notosansjp) 来自 Google Fonts，以 SIL OFL 1.1 分发。示例中的 font.ttc 是原始可变 TTF 文件，文件名用于适配运行时。
- 部分软件基于 FreeType Project。mpg123 Copyright (c) 1995–2020 Michael Hipp and others，LGPL v2.1。第三方许可及声明见 [notices](notices/)。本包不包含商业游戏、密钥、固件、模拟器或用户存档。
