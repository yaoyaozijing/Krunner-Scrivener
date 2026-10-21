# Scrivener Project — KRunner Search Plugin 

## 功能

- 读取 Scrivener 配置文件/注册表中的 `FavoriteProjects` 和 `Recent` 配置项。
- 在 KRunner 中输入 `scrivener` 或 `scriv` 显示收藏和最近项目；也可直接按项目名搜索。
- 可选启用 Baloo 文件索引，搜索不在收藏/最近列表中的项目。
- 回车打开项目；结果的附加动作可在文件管理器中显示项目位置。
- 设置界面：系统设置 → 搜索 → Plasma 搜索，在「Scrivener Projects」一行点击设置按钮，所有选项都在此对话框中。
- 配置文件位置：`~/.config/scrivener-runner/config.json`
- 默认读取Scrivener配置文件： `~/.config/Scrivener/Scrivener.conf`
- 支持中文、英文、日文。

## 安装

### Arch Linux（AUR）

```bash
yay -S krunner-scrivener      # 或 paru -S krunner-scrivener
```

手动构建：

```bash
git clone https://aur.archlinux.org/krunner-scrivener.git
cd krunner-scrivener
makepkg -si
```

插件安装到系统目录 `/usr/lib/qt6/plugins/kf6/krunner/`，设置对话框插件在其下的 `kcms/` 中。系统目录在 Qt 的默认搜索路径内，**不需要** `QT_PLUGIN_PATH` 或环境脚本。

安装或更新后重启 KRunner 即可，无需注销：

```bash
kquitapp6 krunner
```

### 从源码构建

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

依赖：`extra-cmake-modules`、`qt6-base`、`kcoreaddons`、`ki18n`、`krunner`、`kcmutils`。

## 设置对话框

打开方式：**系统设置 → 搜索 → Plasma 搜索**，找到「Scrivener Projects」，点击右侧的设置按钮。

对话框中的选项（对应 `config.json` 的键）：

| 分组 | 选项 | 键 |
| --- | --- | --- |
| 项目来源 | Scrivener 设置文件（留空为默认） | `settings_file` |
| | 包含收藏项目 / 包含最近项目 | `include_favorites` / `include_recent` |
| | 显示已不存在的项目 | `include_missing` |
| 搜索 | 触发关键词（逗号分隔） | `trigger_keywords` |
| | 最多显示结果数 | `max_results` |
| 文件索引 | 搜索 Baloo 已索引的 `.scrivx` | `search_indexed_scrivx` |
| | 索引结果缓存秒数（0 为不缓存） | `index_cache_seconds` |
| 打开项目 | 传给 Scrivener 的目标（`.scrivx` 或 `.scriv` 目录） | `open_target` |
| | Scrivener 命令（留空自动检测） | `scrivener_command` |
| | 自定义启动命令，支持 `{cmd}` `{path}` `{project}` | `launch_command` |
| | 提供“在文件管理器中显示”动作 | `show_reveal_action` |

保存时只改动上述键，配置文件里的其他内容会保留。修改在下一次搜索时即生效，无需重启 KRunner。

## 测试与诊断

安装后重启 KRunner，按 `Alt+Space` 输入 `scrivener`。

```bash
./scripts/check.sh
```

查看插件加载日志（测试前先关闭已有 KRunner）：

```bash
kquitapp6 krunner
QT_DEBUG_PLUGINS=1 krunner 2>&1 | tee /tmp/scrivener-krunner.log
```

## 卸载

```bash
sudo pacman -Rns krunner-scrivener
```

卸载只删除系统文件，不会动用户配置 `~/.config/scrivener-runner/config.json`，需要的话请手动删除。

## 可选：使用 Baloo 文件索引搜索 `.scrivx`

在设置对话框的「文件索引」中勾选即可。需安装`baloo`（默认跟随Plasma安装）：

启用后，插件通过 `baloosearch6`（或 `baloosearch`）查询 Baloo 索引中的文件名，再筛选 `.scrivx` 文件并合并到项目搜索结果。该功能只在输入具体项目名时运行，不会在单独输入 `scrivener` 时列出整个索引。搜索结果只包含已被 Baloo 索引且未被排除的文件；请确认 Plasma「系统设置 → 搜索 → 文件搜索」已启用，并且项目所在目录包含在索引范围内。

未安装 Baloo 搜索命令或索引暂不可用时，插件仍会照常搜索 Scrivener 收藏和最近项目。索引结果默认缓存 30 秒，可在设置中调整。