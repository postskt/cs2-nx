# CS2 NX · v0.15.0 Preview

Nintendo Switch 上的实验性 CatSystem2 兼容运行时。包含 CST 解释器、明文 KIF 资源读取、HG-3 解码、图层合成、OGG 播放和按游戏隔离的存档。项目与原厂无关联。

**[下载预览版](https://github.com/postskt/cs2-nx/releases/tag/v0.15.0)** · 选择 CS2-NX-v0.15.0.zip，GitHub 自动生成的 Source code 不含 NRO 或字体。

## FES 兼容性报告

用 profile_tool.py 新建游戏目录时，如果存在 FES，会在游戏目录生成 fes-audit.json。扫描范围包括已导入的散装文件及经导入器验证的明文 KIF。单独检查解包目录可运行 `python fes_audit.py "解包目录" "report.json"`，支持根目录及 fes.int、fes,int 子目录，输出文件须不存在。

报告中的 commands 统计候选指令行，findings 统计疑点出现次数，affected_scripts 统计涉及的脚本数。files 下的 issues 列出从 1 开始的行号。review 表示通用事件执行器需要核对的命令，partial 表示部分处理或忽略，symbol 表示本文件未解析的名称，errors 记录读取失败。专用界面可能已实现相应功能。扫描不执行分支，不验证参数、素材或剧情可达性，不能据此计算游戏可玩率。

FES 事件支持从本脚本 #MACRO 读取十进制整数定义。可通过 $名称 或 $(基址+偏移) 读写当前脚本使用的全局变量槽。自定义变量名不会自动绑定宿主设置，未定义的名称不会猜测编号。

## 声音和角色设置

配置页用上下键选择基本设置和五条音量滑杆，左右键以 5 个百分点调整，B 返回并保存。在基本设置按 X 切换眨眼、Y 切换口型。总音量会乘到 BGM、音效、角色语音和系统语音上。角色语音播放期间，BGM 取常规值和语音期间值中较低的一项。

通用选择表单可通过 getconf / setconf 读写 vol_master、vol_bgm、vol_se、vol_voice、vol_play，通过 m2_getconf / m2_setconf 读写 eff_blink 和 eff_lip。原版配置页返回时，引擎从 config_sound.fes 的 vol[i] pos 解析五个局部变量，隔离运行 GETCONF 和 SETCONF_VOL。脚本缺失或不匹配时保留引擎控件值。ui.cfg 兼容旧版 4 项和 6 项配置，新增百分比精度扩展。

play 和 sysplay 的索引开关目前只存取数值。独立角色音量、逐角色静音、字体和全部消息速度设置尚未接入。设置界面仍由引擎绘制。

## FES 字符串与动态资源

通用选择表单支持 strvar 单词赋值、get 索引复制、单个 %d 或 %01d 至 %09d 整数占位符。每个表单最多暂存 64 个不同字符串槽，每项上限 95 字节。表单初始化和正常选择成功后提交，试算按钮不会改写剧情字符串。资源键限 47 个 ASCII 字母、数字、下划线或连字符。

$str 编号可用于图片对象文件名、load、next、call 和 execfes。系统音效在确认事件成功后才交给混音器，使用原有系统语音声道。仅处理同一事件最后一个音效请求，不模拟脚本自定义声道、混音参数或随机语音角色。未提供音频时跳过播放。

## FES 按钮定位

通用表单支持按 HG-3 当前帧读取 getsize 宽高，平面图像的可选第三输出暂填 0。keypos 1 支持按钮内的局部坐标表达式。文字排版和容器尺寸尚未接入。

脚本标题菜单与标题 Extra 子菜单在入场动画结束后接受触控。按下高亮，在同一按钮内松开确认，滑出取消。点击区域取移动结束时的普通帧矩形，重叠时选离脚本焦点最近的一项。无法解析焦点时取矩形中心。鉴赏页内部按钮和通用表单仍沿用各自的输入逻辑。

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
- 从源目录顶层导入 .int、.hg3、.png、.ogg、.mpg、.lpb。归档名用 ASCII 字母数字、下划线和连字符。仅支持明文 KIF、64 字节名称、72 字节目录项。脚本为 zlib 压缩 CatScene。默认入口 start.cst，默认优先查找按文件名逆序的 update*.int，再查 scene.int。多个 --script 从左到右优先。松散素材优先于归档。
- `games/<id>/` 位于 SD 卡的 cs2-nx 下。entry.txt 指定入口，scripts.txt 和 mounts.txt 分别指定脚本与素材搜索顺序，每行一个文件名。save.bin、ui.cfg 与 collection*.bin 只在该目录读写。备份时保留整个目录。
- 新游戏默认复制示例中的 Noto Sans JP。缺字时用 --font 指定自己的 TTF/TTC。仅从源码安装时请提供字体，部分模拟器缺少系统字体。默认文本编码 CP932。私有汉化字体映射需要单独适配。
- `fex sel` 可使用游戏目录下的 CP932 choices.txt，每行写表单名、整数返回值、显示文本，用空格分隔。缺少匹配表单会停止推进。请勿随意填写分支返回值。
- 兼容旧目录时移走 active.txt，程序回退到 sdmc:/cs2-v4/。专用 UI 所需的布局、角色索引与原始素材不随本项目分发。

## v0.15.0 使用说明

0.15.0 需要更新 NRO。通用模式的 fex sel 优先从当前游戏目录或 mounts.txt 中的明文 KIF 读取同名 .fes。支持 CP932 文本与 FES 压缩流。可保留原 choices.txt 和 forms.txt 作为回退。现有用户可直接复制小写 .fes 到游戏目录。旧版专用 UI 继续使用原布局。

运行时执行 START、CALL、NEXT、IF/ELSEIF/ELSE/ENDIF、EXIT、数值宏、局部和全局变量、间接坐标、优先级、按钮状态、FOCUS、UNFOCUS、PUSH_L/R、RELEASE_L/R 和部分 WAIT 点击分支。限制 8192 行、16 层调用、每个事件 4096 步。点击先在临时状态执行，成功返回后提交。未支持的控制流可在 fes.log 查看回退指令序号。

仅覆盖特定声明格式的选择窗。支持将 @、局部变量和 _CLICK_L_、_CLICK_R_ 合并判断。手柄 A/B 在有对应 RELEASE 回调且 PUSH 尚未退出时锁定按下对象，实际松开后执行 RELEASE 和 WAIT。触屏轻触仍按一次确认处理。平面切换和显示开关仍按终态处理。设置页仅接入部分对象表。导入工具输出 Skipped 仅表示未生成静态回退表，运行时仍会尝试读取已复制的 FES。

### Extra 鉴赏

通用模式按需加载 ex_cgmode.fes、ex_replaymode.fes、ex_music.fes 和 ex_aftermode.fes。支持兼容名称的背景、角色、页码、系统按钮、POS2 锚点与缩略图 settbl 的局部变量加乘表达式。CG 与回放页解析三组角色的条目数，页容量须分别为 9 和 4。缺少匹配脚本时沿用默认布局。后日谈仍使用默认分组，未执行完整的 Extra 状态机。

FES 事件赋值支持括号、整数四则运算、取余、复合赋值、间接变量读取与 `_FRAME_`。除零和越界读取会拒绝本次赋值。条件与赋值共享表达式解析，支持比较两侧的算式、间接索引、按钮编号及逻辑短路。关闭嵌套图表后，父表单从原帧继续。

图表支持 `execfes` 后紧接 `next 标签` 的调用形式，最多保留五层子脚本。退出时逐层传递 `_EXITCODE_`，`endfes` 将其重置为 -1。全幅淡入淡出读取执行路径上的整数帧数，缺省 30 帧。暂不支持任意位置续执行、返回时再次打开子界面或所有具名系统变量。

回放和后日谈支持 fex sel 选项。方向键选择，A 确认，减号退出。回放禁用存读档及表单系统菜单，缺失表单时返回鉴赏页。

新导入时自动读取 cglist 和鉴赏脚本。也可运行 `python extra_index.py "解包目录" "已有游戏目录"`。存在 extra.index 或 collection*.bin 时跳过，避免改变旧解锁记录的含义。

ZL/ZR 在四页间切换。CG 页 X/Y 换角色，L/R 翻页，方向键移动，A 查看，B 返回。音乐页方向键选择、A 播放、L/R 调节音量，X 暂停或恢复，Y 停止，按下左右摇杆切换上一首或下一首，减号轮换单曲循环、列表循环、随机和单次播放。音频由用户提供。extra.index 每行是类型、从零开始的槽位、资源键，空格分隔。C 为 CG，R 为场景，A 为后日谈，M 为音乐。沿用 collection0.bin 和 collection1.bin 保存已收集项目。更换索引前请备份，旧索引的解锁记录不会自动迁移。

### 回看

在普通对白中按方向键上进入回看，或使用快捷菜单。上、下逐句选择，左、右或 L/R 每次移动四句。A 重播选中行的本地语音，B 停止重播并返回。旁白或缺少语音时不会播放。打开回看会停止当前语音，退出时不自动重播当前剧情。

回看最多显示 64 条对白，按剧情顺序排列。翻页和跨行滚动使用约 170 毫秒的缓动。长对白用 X 看后续文字、Y 返回前段。普通存档和快速存档会在 S2V3 主体后追加带 CRC 的压缩记录，保存最多 63 条先前对白的姓名、正文和语音索引。旧档或附加段损坏时从当前页开始积累。恢复的记录仅供回看，不能作为剧情回退点。通用模式可选用 log.fes、sys_log.hg3、sys_log_scroll.hg3 及配套语音。支持已有对象名、POS2、$str910 图集变量和部分 log/name layout 字号及颜色。点击判定帧仅用于定位。尚未实现全部回看脚本和触屏拖动。

### 存读档对象表

通用模式可选读取 saveload.fes。按对象名合并分散的 FILE、ID.0 至 ID.23 和 POS2 声明。背景、页码、系统按钮、槽位和选择夹使用兼容的对象名。九个 data[i] 坐标来自 POS2 引用的 HG-3 帧，缺失时回退到内置网格。支持 data ptype NUM_O2 的 DATE_Y/M/D/H/N/S 数字定位，缺少数字素材时回退到文字。脚本和素材均由用户提供。

保留 3×3、10 页以及原有存档格式。首次打开时根据 slotNN.bin.ui 中的时间查找最近的普通存档，之后在内存中更新。自动定位需要兼容的脚本和背景。未实现任意网格与完整的 FES 存档命令。测试存档与截图不随包分发。

### 普通存档管理

在存档或读档页选中源槽位。X 复制，Y 移动，ZR 删除。复制或移动时可用 L/R 翻页，方向键选择目标，A 打开确认框。默认选择否，方向键切换，A 确认，B 取消。目标已占用时移动会交换两个槽位，复制会替换目标。覆盖普通存档也需要确认。支持可选的 conf.hg3 图层，缺图时显示文字确认框。按钮事件由引擎处理。

管理操作同时处理 .bin、.bin.ui 和 .bin.bak。删除包括该槽位的备份。复制会先写入临时文件，重命名失败时尝试逆序回滚。断电、介质故障或回滚本身失败时不保证恢复。若出现 .pending 或 .retired 文件，先备份整个游戏目录并核对内容，避免覆盖残留文件。

### 设置页对象表

通用模式可从游戏目录或已挂载的明文 KIF 读取 config.fes 与 config_basic.fes。按 #OBJECT 列名解析 FILE 和 ID.0 至 ID.23，数组子项可继承父项的图集。支持每个脚本最多 128 行对象、每行 24 列。背景、标签、系统按钮、基础设置开关和眨眼口型按钮沿用兼容对象名，缺图时逐项回退。需保留配套 HG-3 素材。脚本不会改变现有控制器映射，设置逻辑、布局和预览文字仍由引擎提供，未实现任意配置脚本执行。

### FES 标题菜单

0.15.0 更新 NRO 后，通用模式会尝试从当前目录或明文 KIF 读取 title.fes。支持 IN2 快速入场、SETBTN_NORMAL 和 SETBTN_EX 两组按钮，按脚本解析底图、帧号、移动、透明度、等待和部分 WAIT 点击分支。需要完整的标题 HG-3 素材。缺少脚本或资源时回退到内置菜单。脚本菜单下按 X 可切换内置菜单，按 A 可跳过入场。设置、存读档和鉴赏页面仍需各自素材与配置。

当前仅支持五项主菜单与六项 Extra 的兼容布局，链接按钮不会打开外部网站。首次入场尝试解析 APPEND_NOTIC_NEXT 到 IN2 之间的分层动画。三张遮罩或必要图层缺失时使用 IN2。纯白遮罩按均匀淡入处理。尚未覆盖启动公告、菜单待机雪花旋转、补丁菜单和退出确认。底图按 1024×768 到 960×720 进行双线性采样，结果缓存供后续帧复用。

### FES 选择窗

新增数组事件、@ 下标判断和系统服务调用。原生表单可打开存档、读档和设置面板。需要相应的 sl_base、sl_panel、sys_saveload_no、sys_config 等 HG-3 文件。子表单支持部分 execfes、settbl、加法、乘法与括号，适用于图表类布局。最多跟随四层子表单。缺少必要的底图时保留当前选择窗。子表单语音事件和任意嵌套界面尚未实现。

将解出的 .fes 放在 --source 指定的目录顶层。导入器将静态表单和部分索引式地图编译为 choices.txt 和 forms.txt，运行时由 fex sel 调用。支持 CP932 文本或 16 字节头后接 zlib 的 FES、单底图、普通和焦点帧、按钮位置、左键分支、PUSH_L、右键取消、常量变量写入和整数退出码。方向键移动，A 确认，B 取消。通用模式另有实验性触摸命中。HG-3 图像须另行提供。

只支持声明式子集。脚本等待和装饰性动画不按原时间线执行。遇到动态表达式、任意子程序或复杂流程会提示 Skipped。实测一组 31 份前端脚本可自动编译 1 份确认窗和 1 份地图。地图支持宏、嵌套数值条件、间接坐标、重叠偏移、前景优先级、可选按钮、焦点动作与音效。静态表不含系统按钮数组。首次解锁动画、标题和设置仍需专用配置。手工编写布局前请先备份。

### OP 和 ED

运行时处理 movie 文件名 与 mov 文件名，按文件名查找游戏目录内同名小写 .mpg。只支持 MPEG-PS 封装、MPEG-1 视频、可选 MP2 音频，最大 1280×720。用 A、B 或减号跳过，加号退出。当前不执行脚本中的跳过权限和音量参数。缺片会跳过。

电脑安装 FFmpeg 后执行下面的命令。文件名应与脚本中的 ASCII 键一致，工具不覆盖已有文件。

    python movies.py D:/cs2-nx/games/mygame C:/clips/op.mp4 C:/clips/ed.wmv

工具输出 480×360、25 fps 的视频。宽屏内容加黑边。无需将 FFmpeg 放到 Switch。播放器使用 [PL_MPEG](https://github.com/phoboslab/pl_mpeg)，许可见 notices/pl_mpeg.txt。

### BGM

4 路独立立体声 OGG Vorbis 轨道，编号 0 到 3。示例指令 bgm 1 rain、bgm 1 vol 60、bgm 1 fade 120 0 100、bgm 1 end 60。时长按 60 Hz 脚本帧转换，音量范围 0 到 100。支持以源 PCM 样本为单位的 LOOPSTART、LOOPEND 或 LOOPLENGTH 注释。缺少有效循环区间时回到整曲循环。每页提交最终轨道状态，页内多次连续变化可能合并。

### 存档

先备份旧目录。新版可读 S2V1 和 S2V2，再次保存时写 S2V3。最新一次覆盖前的存档保留为 .bak。主文件缺失时尝试读取备份，校验失败时请保留损坏文件并手动恢复备份。新档包含场景游标、变量、页面状态、表单焦点、BGM 采样位置及渐变进度。脚本内容校验不一致时拒绝载入。旧档没有的轨道状态无法追溯。存档按对白页恢复，不保存历史页环形缓冲区、视频中间帧、语音解码器和瞬时骨骼状态。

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

### 动画与图像兼容

标题和选择窗共享按 60 Hz 脚本时间采样的曲线，支持部分 fade、move、arc、mrot、mcrot、mscale 和 wipe 写法。同一对象可保留 8 个历史切换点和当前轨迹。wait 按已排程的最晚结束时间推进，wait N 按脚本时钟推进。弧线横纵轴独立采样。超出容量或未支持的写法可能回退或省略效果。HG-3 解码支持小图块补齐至 1024 字节，输出仍按实际尺寸裁切。
