# 联拼 · Ubuntu 22.04 中文输入法

适用于本机 x86_64、Fcitx 5.0.14 和 libime 1.0.11。联拼是独立输入法引擎，复用系统简体中文词库和离线语言模型。原来的拼音保留在同一输入法组中。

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

提交中文后，联拼从本地语言模型取候选，对常用短语和机器人相关术语补充固定联想。直接输入下一段拼音会替换联想栏。学习结果只保留在当前输入法进程中。标记为密码或敏感的输入框不参与拼音转换。

## 切换和恢复

如果某个应用没有切换，先重新聚焦输入框，必要时重开该应用。右上角输入法菜单可切换到原来的「拼音」。终端运行 `fcitx5-remote -s lianpin` 可切回联拼。

要恢复安装前的输入法组和快捷键，先完成正在输入的文字，再执行以下命令。脚本使用首次安装时的备份，安装后对 profile 和 config 的修改也会被还原，原有拼音用户词典不会被覆盖。

```bash
bash ~/codex/lianpin/restore.sh
```

## 开发和测试

本机编译使用系统 g++、Boost 头文件和 Ubuntu 开发包，开发包只解压到 build。测试用独立 D-Bus 会话，不会向正在使用的文档发送键盘事件。

```bash
cd ~/codex/lianpin
bash compile.sh
dbus-run-session -- bash isolated.sh
```

看到 PASS 后，如需重新安装，可运行 `bash install.sh`。安装器为这台机器的原始配置设计，会重设当前输入法组并重启 Fcitx5。插件位于 ~/.local/lib/lianpin/liblianpin.so，备份位于 ~/.local/state/lianpin/original/。固定联想词可编辑 lianpin.cpp 中的 common 表，重新编译、测试和安装后生效。
