# Scrivener Projects for KRunner

Search and open your Scrivener projects from KRunner: favorites, recent projects and, optionally,
every `.scrivx` project in the Baloo file index. Works with the Linux version of Scrivener and with
Scrivener for Windows in Wine.

- **Install:** `install.sh` builds the plugin from the source in this folder and copies it to `/usr`.
  It needs a C++ compiler and the development files of Qt 6 and KDE Frameworks 6; if they are missing,
  it shows the command for your distribution and asks before running it. It asks for your password.
- **Arch Linux:** use the AUR package `krunner-scrivener` instead. It also contains a Plasma widget.
- **Use:** open KRunner and type `scrivener`, or at least two characters of a project's name.
- **Settings:** System Settings > Search > Plasma Search > Scrivener Projects.
- **Uninstall:** `uninstall.sh` removes those files again and keeps your settings.
- After a larger Plasma or Qt update, reinstall the plugin if it no longer shows up.

Source code and bug reports: https://github.com/yaoyaozijing/Krunner-Scrivener (MIT license)
