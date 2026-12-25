# 联拼 · Ubuntu 中文输入法

支持 x86_64 上的 Ubuntu 22.04（Fcitx 5.0.14、libime 1.0.11）和 Ubuntu 26.10（Fcitx 5.1.22、libime 1.1.15）。联拼是独立输入法引擎，复用系统简体中文词库和离线语言模型。默认输入法组只包含联拼与美式英文键盘。安装联拼不会卸载其他软件。

## Ubuntu 26.10 桌面设置

先启动 Fcitx 5，在配置工具中保存全局配置和输入法组，确保 `~/.config/fcitx5/config` 和 `profile` 已生成。按文末步骤编译和测试后再安装。安装器会识别新版配置中的注释默认值，启用联拼。保留原版拼音时，左 Shift 仍可切换中英文。

GNOME Wayland 下如果尚未配置 Fcitx 5 自动启动，可将 `/usr/share/applications/org.fcitx.Fcitx5.desktop` 复制到 `~/.config/autostart/`。注销再登录后检查输入法。可选清理会影响所有用户，请先预览卸载清单。

## 可选中文扩展词库

本版增加大语言模型、向量数据库、检索增强生成等内置技术词，不下载也可用。更大的词库由 `build_packs.py` 在本机构建，**不随仓库分发，不自动联网或安装定时任务**。已有安装先按文末步骤编译、测试并安装新版联拼插件，否则旧插件不会读取 `packs.dict`。

使用桌面用户在仓库目录运行，需要 `libime-bin` 中的 `libime_pinyindict` 和系统 `/usr/share/libime/sc.dict`。默认组合另需 Python 的 `pypinyin`，推荐在项目虚拟环境运行；已有 uv 可直接用下面的命令：

```bash
# 标准：万象常用词、多音、人名、地名 + 清华 IT、成语、财经、法律
uv run --no-project --with pypinyin==0.55.0 python build_packs.py --install
# 或仅万象基础组合（只需 Python 3 标准库和 libime-bin）
python3 build_packs.py --core-only --install
```

选择其中一条即可。结束当前输入后重启 Fcitx5 生效。省略 `--install` 则只生成 `build/packs/packs.dict`，不会改动桌面。`--install` 使用 `${XDG_DATA_HOME:-$HOME/.local/share}/lianpin/`，不会合并或覆盖个人记录。停用只需将该目录内的 `packs.dict` 移走并重启 Fcitx5。更新前可将原 `packs.dict`、`packs.json` 与 `packs-*-LICENSE*` 一起备份。

| 参数 | 来源和内容 | 使用条件 |
|---|---|---|
| 默认包含 | [万象](https://github.com/amzxyz/rime-wanxiang-data) 单字、基础词、兼容读音、地名、名人和艺人 | 自行维护的原创数据 CC BY 4.0，遵守署名、许可链接和修改说明；不取上游代码 |
| 默认包含，`--core-only` 跳过 | [THUOCL](https://github.com/thunlp/THUOCL) 四类词表，由 pypinyin 生成读音 | MIT，保留声明；自动读音可能有误 |
| `--special` | 万象医学、药品、化学、物种、方言、诗词；启用 THUOCL 时还加医学、地名、历史名人、动物、汽车、食品 | 同上 |
| `--ice` | [雾凇](https://github.com/iDvel/rime-ice) base、ext | GPL-3.0；需另核第三方词表权利 |
| `--area 3` 或 `--area 4` | [AreaCity](https://github.com/xiangyuecn/AreaCity-JsSpider-StatsGov) 省市区县或扩至乡镇街道 | 项目 MIT 不替代各数据源许可 |
| `--hot pinned` 或 `--hot latest` | [搜狗流行新词转换项目](https://github.com/ASC8384/SogouPopularDict) 当前版，固定快照或手动取最新 | 工具 MIT 不等于源数据授权 |

**在确认有权使用相应数据后**，可组合选项。例如，在不安装的情况下测试所有来源：

```bash
uv run --no-project --with pypinyin==0.55.0 python build_packs.py --special --ice --area 4 --hot pinned
LIANPIN_TEST_PACK=build/packs/packs.dict bash isolated.sh
```

要启用该组合，在构建命令末追加 `--install`。每次重新生成的是所选组合的**完整替换**，更新热词时请保留其他参数，改用 `--hot latest`；不累积历史热词。请勿将未核清权利的数据包作为产品附件分发。

- [来源清单](dictionary-sources.json) 固定 GitHub 提交及 Git blob 编号。首次仅取所选数据及许可至 `build/sources/`；缓存齐全可加 `--offline`（不能和 `--hot latest` 同用）。`--offline` 只约束构建脚本，uv 首次获取 Python 依赖另需联网。更新主词表需复核新版许可并同步修改清单。生成的 `packs.json` 记录具体上游版本、文件、转换方式及二进制摘要。
- 只接收 1–16 个汉字且音节受本机 libime 支持的行，保留不同读音，排除系统已有的同词同音。分文件限额和对数调权，同一词音取最大权重，不累加到个人使用次数。使用 libime 完整匹配子词典，不扩展句内分词；个人短语和已学习候选仍按原规则提前。构建、回读通过后才原子替换二进制，未安装或加载报错时继续使用原词库。
- 在 Ubuntu 22.04 上使用该快照：标准组合约 34.3 万条、11.1 MiB，五来源加专项组合约 61.2 万条、20.5 MiB。实际数量取决于系统词典、工具和所选来源。测试转换可运行 `python3 -m unittest test_packs`；编译插件后可用 `LIANPIN_TEST_PACK=fixture bash isolated.sh` 验证独立词包加载。

## 本地学习和旧词库迁移

联拼直接使用系统 libime 词库、本地语言模型和个人记忆。无需另外下载扩展词库。若曾安装旧版本的每周更新任务，升级前运行 `systemctl --user disable --now lianpin-dictionary.timer` 停止更新。新版不再加载旧的 `extra.dict`。

如需迁移原版 Fcitx5 拼音，请先备份 `~/.local/share/fcitx5/pinyin/` 和 `~/.local/share/lianpin/`。安装 Ubuntu 的 `libime-bin` 或确保 `libime_history` 和 `libime_pinyindict` 在 PATH 中。用当前桌面账户在仓库目录运行以下命令，然后重启 Fcitx5。

```bash
python3 migrate.py
```

脚本从旧的 `user.dict` 和 `user.history` 提取词频，只统计同一历史条目内的相邻词。可用 `--extra-words /path/to/words.txt` 额外导入本机纯中文词表，每行计一次。每次都用指定来源重新生成 `imported.tsv`，重复执行不会累加，也不会改写原输入法的文件或联拼新学的词频。读音不确定的词仅用于重排已有完整候选。只见过一次的词可在首选之后找到。

## 上下文联想和长期记忆

- 中文连续确认两个词，同样的组合出现至少两次后，确认前一个词会优先联想后一个词。用数字键选取联想。
- 英文用 Tab 选词，或输入完整单词后按空格、回车、英文逗号或句号。词典中至少三个字母的单词会累计词频。输入相同前缀时优先显示常用词，前一个词也会影响排名。
- 上下文只用同一输入框内最近确认的一个词，30 秒后失效。切换焦点、切换输入法或结束句子会清除当前上下文。历史统计在重启后保留。

本地数据位于 `~/.local/share/lianpin/`，遵循 XDG_DATA_HOME。中文词频存于 `frequency.tsv`，英文词频和中英文相邻词对存于 `memory.tsv`，迁移结果存于 `imported.tsv`。三者都是仅当前用户可读写的明文文件，可能包含私人词句。请勿分享或提交到版本库。程序不上传输入内容。要清空记忆，先退出 Fcitx5，将这三个文件移出该目录，再启动 Fcitx5。个人短语保留。

## 英文单词补全

在联拼中轻按左 Shift 切到美式英文键盘。连续输入至少 3 个英文字母后，在有匹配项时显示最多 5 个单词。字母照常写入应用，只有选词时才补上剩下的部分，不自动加空格。

| 英文模式操作 | 效果 |
|---|---|
| 输入 `pyth`，按 Tab | 补成 `python` |
| 输入 `Hel` 或 `HEL`，按 Tab | 补成 `Hello` 或 `HELLO` |
| 输入 `prog`，按上下键，再按 Tab | 选择候选词并补全，也可直接点击 |
| 按 Esc | 收起候选，保留已输入的字母。此时再按 Tab 可使用应用原来的 Tab 功能 |
| 按空格、回车或数字 | 按原键输入，不接受候选 |

补全复用本机英文词典和内置技术词，按前缀匹配，保留已输入的大小写。未确认的英文前缀不保存。应用标记为密码、敏感、终端、邮箱或网址的输入框不启用补全。未安装英文词典时只提供内置词。中文模式的 Tab 仍用于移动拼音候选光标。

## 试一试

| 操作 | 结果 |
|---|---|
| 输入 nihao 或 nh，空格，再按 1 | 你好世界 |
| 输入 jintian，空格，再按 1 | 今天天气 |
| 输入 jiqiren，空格，再按 2 | 机器人仿真 |
| 输入 jintiantianqihenhao，空格 | 今天天气很好 |
| 轻按左 Shift | 切换中英文。中文模式下有待选字母时，先原样输入再切到英文。例如输入 `nihao` 后轻按左 Shift 得到 `nihao`，按空格则确认中文首选。按住 Shift 输入大写字母仍可正常混输 |
| 拼音输入中按 Enter | 原样输入字母，例如 ubuntu |
| 数字 1–7 或点击候选 | 选当前页的字词或联想词 |
| 上下方向键或 Tab | 移动候选光标 |
| 拼音输入时按减号、等号 | 上一页、下一页 |
| Esc | 取消当前拼音或收起联想。紧接着输入数字时可先按 Esc |

提交中文后，联拼从本地语言模型取候选，对常用短语和机器人相关术语补充固定联想。直接输入下一段拼音会替换联想栏。

## 本地词频、纠错和中英文混输

同一拼写下，选中两次及以上的中文候选按累计使用次数提前，个人短语始终优先。例如 `fangzhen` 默认首选“仿真”，多次选择“方针”后可以改为首选“方针”。每次首次修改后约 1.5 秒批量保存，正常退出也会保存。重启输入法后仍然有效。

词频文件 `~/.local/share/lianpin/frequency.tsv` 仅当前用户可读写，按拼写、确认的中文词句和次数以明文保存。只学习纯小写字母拼写对应的纯中文结果，最多 16 个汉字。回车原样输入、个人短语和带英文或数字的候选不写入词频。应用标记为密码或敏感的输入框会跳过联拼处理。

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

**只适用于 Ubuntu 22.04 或 26.10 的 GNOME 桌面和美式键盘布局。** 先在仓库目录编译、测试、安装联拼，确认能打字和切换英文。以下命令都从仓库目录运行，使用当前桌面账户，不要给整个脚本加 sudo。

1. 预览待卸载的软件包。默认只读，如果都已卸载会直接退出。

```bash
bash remove-other-imes.sh
```

2. 确认这台机器的所有用户都不需要旧输入法后，再运行下面的命令。按提示输入 YES，核对 APT 列表后再确认。

```bash
bash remove-other-imes.sh --apply
```

脚本仅处理 IBus 主程序、IBus 拼音和码表、Fcitx5 原版拼音、码表及相关组件。26.10 还会处理注音、m17n、仓颉、速成和云拼音等组件。完整清单位于 [脚本](remove-other-imes.sh) 的 targets 数组。若 APT 模拟结果包含清单外的变更，脚本会中止。不会执行 autoremove 或删除用户词库。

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

编译需要 g++、Boost 头文件和 curl。Ubuntu 26.10 的 Fcitx 和 libime 头文件需要 C++20。编译脚本将输入法开发包解压到 build。隔离测试需要 dbus-run-session、gdbus、python3-dbus 和 python3-gi。测试用独立 D-Bus 会话，不会向正在使用的文档发送键盘事件。

```bash
bash compile.sh
bash isolated.sh
```

隔离测试会检查候选、短语重载、敏感输入和重启后的词频。看到 `PASS after Fcitx restart` 后，如需重新安装并保留备用拼音，可运行 `bash install.sh --keep-pinyin`。如果已经卸载原版拼音，请使用 `bash install.sh`。安装器会重设当前输入法组并重启 Fcitx5。插件位于 ~/.local/lib/lianpin/liblianpin.so，备份位于 ~/.local/state/lianpin/original/。固定联想词可编辑 lianpin.cpp 中的 common 表，重新编译、测试和安装后生效。
