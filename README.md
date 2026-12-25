# Scrivener Project — KRunner Search Plugin & Plasma Widget

## 功能

- 读取 Scrivener 的 `FavoriteProjects` 和 `Recent` 配置项，来源二选一：配置文件，或指定 Wine 前缀中的注册表。
- 在 KRunner 中输入 `scrivener` 或 `scriv` 显示收藏和最近项目；也可直接按项目名搜索。
- 收藏、最近、文件索引分组显示，使用 `.scrivx` 文档图标并带不同颜色的角标。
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

### KDE Store

`store/package.sh` 生成 `store/krunner-scrivener.tar.gz`，用于上传到 KDE Store 的 App Runners 分类（只含 KRunner 插件，不含小部件）。从商店安装时，`install.sh` 会在终端中编译插件并安装到 `/usr`，`uninstall.sh` 负责删除。

### 从源码构建

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

只构建 KRunner 插件：加上 `-DBUILD_APPLET=OFF`，此时不需要 `kirigami`、`libplasma` 和 `qt6-declarative`。

依赖：`extra-cmake-modules`、`qt6-base`、`kcoreaddons`、`ki18n`、`kio`、`krunner`、`kcmutils`、`kirigami`、`libplasma`、`qt6-declarative`。

## 设置对话框

打开方式：**系统设置 → 搜索 → Plasma 搜索**，找到「Scrivener Projects」，点击右侧的设置按钮。

对话框中的选项（对应 `config.json` 的键）：

| 分组 | 选项 | 键 |
| --- | --- | --- |
| 项目来源 | 项目读取自：`file`（设置文件，默认）或 `registry`（Wine 注册表） | `settings_source` |
| | Scrivener 设置文件（留空为默认），来源为 `file` 时使用 | `settings_file` |
| | Wine 前缀（留空为 `~/.wine`），来源为 `registry` 时使用 | `wine_prefix` |
| | 包含收藏项目 / 包含最近项目 | `include_favorites` / `include_recent` |
| | 显示已不存在的项目 | `include_missing` |
| 搜索 | 触发关键词（逗号分隔） | `trigger_keywords` |
| | 最多显示结果数 | `max_results` |
| 文件索引 | 搜索 Baloo 已索引的 `.scrivx` | `search_indexed_scrivx` |
| | 索引结果缓存秒数（0 为不缓存） | `index_cache_seconds` |
| 打开项目 | 传给 Scrivener 的目标（`.scrivx` 或 `.scriv` 目录） | `open_target` |
| | Scrivener 命令（留空自动检测） | `scrivener_command` |
| | 自定义启动命令，支持 `{cmd}` `{path}` `{unixpath}` `{project}` | `launch_command` |
| | 提供“在文件管理器中显示”动作 | `show_reveal_action` |

保存时只改动上述键，配置文件里的其他内容会保留。修改在下一次搜索时即生效，无需重启 KRunner。

## 桌面小部件

「Scrivener 项目」小部件依次列出收藏、最近，以及文件索引中的所有项目（需在设置中启用文件索引，不受结果数量上限限制），在搜索框中输入即可搜索。右键桌面 →「添加或管理挂件」中搜索 `Scrivener` 添加；也可以放到面板上，以图标形式弹出。

- 与 KRunner 插件共用同一套搜索逻辑和设置（来源、Wine 前缀、文件索引、启动命令等）；右键菜单中的「配置…」可修改这些设置，改动对 KRunner 同样生效。
- 右上角的按钮（或设置页）在列表和网格之间切换，每个小部件各自记住。
- 输入 1 个字符即开始搜索。回车打开选中项目，上下键选择，Esc 清空。
- Scrivener 的收藏/最近列表或设置改变后自动刷新。

## 在 Wine 中运行的 Scrivener

在设置对话框中把「项目读取自」改为「Wine 注册表」，并填写 Wine 前缀。插件只读取前缀中的 `user.reg` 和 `system.reg`，不会启动 Wine 或修改注册表。Wine 写入注册表文件有延迟，刚打开过的项目可能要稍后才出现。

- 启动时自动从该前缀中查找 `Scrivener.exe`，并把项目路径转换为 Windows 路径（如 `Z:\home\...`）。此时始终传递 `.scrivx` 文件，`open_target` 不起作用。
- 来源为设置文件、但系统中只有 Wine 版 Scrivener 时，也会用同样的方式启动。
- 自定义启动命令中，`{path}` 在 Wine 下是 Windows 路径，`{unixpath}` 始终是 Linux 路径。占位符无需加引号，路径中可以有空格。

## 测试与诊断

安装后重启 KRunner，按 `Alt+Space` 输入 `scrivener`。

```bash
./scripts/check.sh
```

运行单元测试：

```bash
cmake -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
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