# CS2 NX v0.18.0-rc.1

这是供短期试用的候选版。运行包只附带合成示例与开源字体。Switch 实机和长时间运行测试尚未完成。

## 升级前先备份

退出程序，备份整份 `cs2-nx` 数据目录，包括 `active.txt` 和所有游戏子目录。旧布局请备份 `cs2-v4`。已有用户仅替换 `switch/cs2-nx/cs2.nro`，不要用示例覆盖现有配置。原先使用旧布局时，新增示例的 active.txt 会切换到 demo。

本版可读 S2V1 至 S2V4，写入 S2V5。旧引擎无法载入新档。回退时同时恢复旧 NRO 和升级前的数据备份。

## 首次使用

1. 校验压缩包的 SHA-256，与同目录的 SHA256SUMS 比较。
2. 将运行包内的 `switch` 和 `cs2-nx` 两个目录复制到空白 SD 测试目录根部，启动 `switch/cs2-nx/cs2.nro`，先验证 demo。
3. 用 Python 3 在解压目录运行下列命令。将 SD 根目录、游戏 ID、明文素材目录和入口脚本换成实际值。导入会切换 active.txt，已有同名目录会拒绝覆盖。

```sh
python profile_tool.py "./sd" mygame --source "./plain" --entry start.cst --script scene.int
python route_audit.py "./sd/cs2-nx/games/mygame"
python asset_audit.py "./sd/cs2-nx/games/mygame" "./assets-report.json"
```

仅使用有权使用的明文文件。脚本和资源报告用于定位疑点，无法证明全部剧情可达。请为输出报告选择尚不存在的文件名。导入器支持的目录和文件类型见 [README](README.md)。

## 本版变化

- 六层前景支持纯色、透明度、分段位移和淡变。两路雪花可跨对白保留。存档记录前景终态和天气参数。
- 缓存口型索引并预读音乐。角色入场首帧支持 GPU 直出，减少 CPU 回读。ARM NEON 加速透明图层混合。
- 新增路线与素材检查工具。源码附带路线存读档回归和 MPEG 离线解码测试。

## 验证范围与限制

发布前在一套本地测试数据上对照了 8 组路线，检查了 825 次状态恢复。Ryujinx 短测覆盖双人同屏、地图子菜单和图表返回。OP 和三段 ED 的离线解码到达片尾，完整播放返回剧情仍待验证。

双人场景首次加载和切换仍可能出现数百毫秒停顿。角色动态效果和雪花轨迹为近似实现。完整原生 E-mote、通用粒子脚本和全部 FES 指令尚未覆盖。不同作品需要各自的资源与配置。
