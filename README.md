# 联拼 · Ubuntu 22.04 中文输入法

适用于本机 x86_64、Fcitx 5.0.14 和 libime 1.0.11。联拼是独立输入法引擎，复用系统简体中文词库和离线语言模型。默认输入法组只包含联拼与美式英文键盘。安装联拼不会卸载其他软件。

## 本地分支的离线词库更新

联拼输入和预测都在本机完成。独立的用户级定时任务每周一 09:00（本机时区）检查
[雾凇拼音扩展词库](https://github.com/iDvel/rime-ice/blob/main/cn_dicts/ext.dict.yaml)。
任务只向 GitHub 请求公开词库的版本和文件，不读取输入内容、个人词典或历史。
未登录时错过的任务会在下次用户服务启动后补跑。

使用当前桌面账户，在本目录完成编译和隔离测试后运行以下命令。第一条命令
保留原版 Fcitx5 拼音作为备用，使用美式键盘并默认激活联拼。第二条命令
安装每周更新任务并立即同步一次，需要系统已安装 libime-bin。

```bash
bash install.sh --keep-pinyin
bash enable-dictionary-updates.sh
```

本机轻按 Shift 切换英文和当前中文输入法。联拼状态按 Ctrl 加左 Shift
切换到备用拼音，按 Ctrl 加右 Shift 可以切回。备用拼音沿用自己的云拼音设置。

扩展词库只补充完整匹配的拼音候选，不覆盖系统词库、个人学习数据或固定的下一词联想。
更新程序检查 Git 文件编号及大小，过滤词条后用 libime 编译并回读验证。
成功后原子替换 `~/.local/share/lianpin/extra.dict`（遵循 XDG_DATA_HOME）。
下次激活联拼时加载新词库，无需重启。断网或校验失败时保留原词库。

查看计划、查看上次结果、手动同步和停止自动更新分别使用以下命令。

```bash
systemctl --user list-timers lianpin-dictionary.timer
journalctl --user -u lianpin-dictionary.service -n 10 --no-pager
systemctl --user start lianpin-dictionary.service
systemctl --user disable --now lianpin-dictionary.timer
```

停用定时任务会保留本地词库。`bash restore.sh` 也会停用定时任务并恢复首次安装前的输入法配置。
需要保留备用拼音时，请跳过下面的清理步骤。

## 英文单词补全

在联拼中轻按左 Shift 切到美式英文键盘。连续输入至少 3 个英文字母后，在有匹配项时显示最多 5 个单词。字母照常写入应用，只有选词时才补上剩下的部分，不自动加空格。

| 英文模式操作 | 效果 |
|---|---|
| 输入 `pyth`，按 Tab | 补成 `python` |
| 输入 `Hel` 或 `HEL`，按 Tab | 补成 `Hello` 或 `HELLO` |
| 输入 `prog`，按上下键，再按 Tab | 选择候选词并补全，也可直接点击 |
| 按 Esc | 收起候选，保留已输入的字母。此时再按 Tab 可使用应用原来的 Tab 功能 |
| 按空格、回车或数字 | 按原键输入，不接受候选 |

补全复用本机英文词典和内置技术词，按前缀匹配，保留已输入的大小写。英文前缀不写入个人词频。应用标记为密码、敏感、终端、邮箱或网址的输入框不启用补全。未安装英文词典时只提供内置词。中文模式的 Tab 仍用于移动拼音候选光标。

## 试一试

| 操作 | 结果 |
|---|---|
| 输入 nihao 或 nh，空格，再按 1 | 你好世界 |
| 输入 jintian，空格，再按 1 | 今天天气 |
| 输入 jiqiren，空格，再按 2 | 机器人仿真 |
| 输入 jintiantianqihenhao，空格 | 今天天气很好 |
| 轻按左 Shift | 切换中文和英文。先完成正在输入的词，避免丢弃未提交的拼音 |
| 拼音输入中按 Enter | 原样输入字母，例如 ubuntu |
| 数字 1–7 或点击候选 | 选当前页的字词或联想词 |
| 上下方向键或 Tab | 移动候选光标 |
| 拼音输入时按减号、等号 | 上一页、下一页 |
| Esc | 取消当前拼音或收起联想。紧接着输入数字时可先按 Esc |

提交中文后，联拼从本地语言模型取候选，对常用短语和机器人相关术语补充固定联想。直接输入下一段拼音会替换联想栏。

## 本地词频、纠错和中英文混输

同一拼写下，选中两次及以上的中文候选按累计使用次数提前，个人短语始终优先。例如 `fangzhen` 默认首选“仿真”，多次选择“方针”后可以改为首选“方针”。每次首次修改后约 1.5 秒批量保存，正常退出也会保存。重启输入法后仍然有效。

词频文件 `~/.local/share/lianpin/frequency.tsv` 仅当前用户可读写，按拼写、确认的中文词句和次数以明文保存。只学习纯小写字母拼写对应的纯中文结果，最多 16 个汉字。回车原样输入、个人短语和带英文或数字的候选不写入词频。应用标记为密码或敏感的输入框会跳过联拼处理。每周更新的扩展词库与个人数据分开保存。

普通拼音词的纠错候选会尝试一次相邻换位、邻键误触、多打或漏打，适用于 4 到 24 个字母。连续输入较长拼音时，联拼还会检查不完整音节，尝试纠正局部换位。只有语言模型认为新拼法明显更合理时，才会把修正结果放到首位。

| 在中文模式输入 | 候选示例 |
| --- | --- |
| `nihoa`、`niho`、`nihap`、`niihao` | 你好（纠错候选） |
| `lunzujiqiren`、`lzjqr` | 轮足机器人 |
| `qhxx`、`ydkz`、`jqrfz` | 强化学习、运动控制、机器人仿真 |
| `ros2`、`mujoco`、`isaacgym`、`cpp` | ROS2、MuJoCo、Isaac Gym、C++ |
| `shiyongros2jinxingfangzhen` | 使用ROS2进行仿真 |
| `zaimujocozuofangzhen` | 在MuJoCo做仿真 |
| `zhegeshurufazhichiwindwosma` | 这个输入法支持Windows吗 |
| `woxiangwenwnekanzhegshurufanengbunyongzaiwindows` | 我想问问看这个输入法能不能用在Windows |
| `woyongpyhtonxiedaima` | 我用Python写代码 |
| `zaiwindows11shangyongpython` | 在Windows 11上用Python |
| `wodecomptuer` | 我的computer（需 Fcitx 英文词库） |

在联拼中文模式下连续键入小写拼音和英文，按空格确认首选。按回车可以原样提交当前输入串。数字或加号可以接在已知名称或短语编码中，例如 `ros2`、`windows11`、`C++`。因此在 `windows` 后按 1 会继续输入版本号，选第一项请按空格。

联拼结合拼音音节、[内置技术名称](terms.h) 和本地 Fcitx 英文词典 `/usr/share/fcitx5/spell/en_dict.fscd` 判断分界。常用英文词可纠正一次相邻换位，较长的技术名称还可纠正部分漏字母、重复和邻键误触。若英文词典不可用，联拼尝试读取 `/usr/share/dict/american-english`，两个文件都缺失时仍可识别内置名称。整个过程不联网。

英文与完整拼音重合时通常优先中文，例如 `women` 会出“我们”。陌生名称可保留大写开头或用英文单引号分隔，例如 `woyongMyTool'kaifa`。混输只作用于通过联拼键入、尚未确认的文字，不会修改已提交或粘贴的文字。

## 个人短语

编辑 `~/.config/lianpin/phrases.txt` 并以 UTF-8 保存。下次开始输入时自动重载。每行用一个小写字母开头，编码可以包含数字，最长 48 位。等号右边的内容可包含空格。同一编码可写多行，按文件顺序排列。以 `#` 开头的行是注释。

```text
fzcs=开始仿真测试
fzcs=仿真测试完成
r2kz=ROS2 控制器
```

输入 `fzcs` 后按空格可输出“开始仿真测试”，按 2 可输出“仿真测试完成”。安装器只在短语文件不存在时复制 [示例文件](phrases.txt)。设置 XDG_CONFIG_HOME 或 XDG_DATA_HOME 时，配置和数据路径遵循对应目录。

## 可选清理：仅保留联拼和英文键盘

**只适用于 Ubuntu 22.04 GNOME 和美式键盘布局。** 先在仓库目录编译、测试、安装联拼，确认能打字和切换英文。以下命令都从仓库目录运行，使用当前桌面账户，不要给整个脚本加 sudo。

1. 预览待卸载的软件包。默认只读，如果都已卸载会直接退出。

```bash
bash remove-other-imes.sh
```

2. 确认这台机器的所有用户都不需要旧输入法后，再运行下面的命令。按提示输入 YES，核对 APT 列表后再确认。

```bash
bash remove-other-imes.sh --apply
```

脚本仅处理 IBus 主程序、IBus 拼音和码表、Fcitx5 原版拼音、码表及相关组件。完整清单位于 [脚本](remove-other-imes.sh) 的 targets 数组。若 APT 模拟结果包含清单外的变更，脚本会中止。不会执行 autoremove 或删除用户词库。

卸载软件包影响全机。脚本仅为当前账户重设 GNOME 输入源及 Fcitx5 输入法组，并重启输入法。其他账户如需 IBus，请跳过这一步。联拼依赖的框架、词库和语言模型会标为手动安装。

3. 如需撤销，使用清理时打印的恢复命令。以下示例中的编号需要换成自己的备份名。

```bash
ls ~/.local/state/lianpin/
bash remove-other-imes.sh --restore cleanup.XXXXXXXX
```

恢复时会从当前 APT 软件源重新安装之前移除的包，并恢复清理前的输入法组、联拼图标配置和 GNOME 输入源。软件包版本可能变化，手动安装标记会保留。若还要卸载联拼，先恢复旧输入法，再执行下一节的步骤。

## 切换和恢复

如果某个应用没有切换，先重新聚焦输入框，必要时重开该应用。终端运行 `fcitx5-remote -s lianpin` 可切回联拼。

要恢复安装前的输入法组和快捷键，先完成正在输入的文字，再执行以下命令。脚本使用首次安装时的备份，安装后对 profile 和 config 的修改也会被还原，原有拼音用户词典不会被覆盖。

```bash
bash restore.sh
```

## 开发和测试

本机编译使用系统 g++、Boost 头文件和 Ubuntu 开发包，开发包只解压到 build。测试用独立 D-Bus 会话，不会向正在使用的文档发送键盘事件。

```bash
bash compile.sh
bash isolated.sh
```

隔离测试会检查候选、短语重载、敏感输入和重启后的词频。看到 `PASS after Fcitx restart` 后，如需重新安装并保留备用拼音，可运行 `bash install.sh --keep-pinyin`。安装器会重设当前输入法组并重启 Fcitx5。插件位于 ~/.local/lib/lianpin/liblianpin.so，备份位于 ~/.local/state/lianpin/original/。固定联想词可编辑 lianpin.cpp 中的 common 表，重新编译、测试和安装后生效。
