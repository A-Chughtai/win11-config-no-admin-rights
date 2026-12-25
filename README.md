# Windows 11 terminal setup without admin rights

Git Bash + Alacritty + tmux (psmux) + a custom fastfetch, in Gruvbox Dark.
Everything installs into your own user profile, so no step needs administrator rights.

You can follow this by hand or give it to an AI agent. Agents: read [Rules for AI agents](#rules-for-ai-agents) first.

## What you get

| Part | What it is | Installed to |
|---|---|---|
| Git Bash | The shell, with a fast custom prompt | `%LOCALAPPDATA%\Programs\Git` |
| Alacritty | The terminal (portable exe) | `%LOCALAPPDATA%\Alacritty` |
| psmux | A native Windows tmux. It provides the `tmux` command, no WSL needed | WinGet's user packages folder |
| JetBrainsMono Nerd Font | Font with the icons used by the prompt and fastfetch | `%LOCALAPPDATA%\Microsoft\Windows\Fonts` |
| fastfetch | System info, built from `fastfetch.cpp` (not the public fastfetch project) | `~/bin/fastfetch.exe` |

## Files in this repo

`~` is `C:\Users\<you>`.

| File | Goes to | Must be edited? |
|---|---|---|
| `.bashrc` | `~/.bashrc` | No |
| `git-prompt.sh` | `~/.config/git/git-prompt.sh` | No |
| `.psmux.conf` | `~/.psmux.conf` | **Yes**, contains the Git path |
| `alacritty.toml` | `%APPDATA%\alacritty\alacritty.toml` | **Yes**, contains the Git path and home folder |
| `fastfetch.cpp` | Compiled to `~/bin/fastfetch.exe` | No |

The two "Yes" files hold absolute paths with `YOUR_NAME` as the username. Step 5 fills in the real paths for you. If you later copy your live files back into this repo, put `YOUR_NAME` back before committing.

Note the two AppData folders: the Alacritty **exe** is in `Local`, its **config** is in `Roaming` (`%APPDATA%`).

## Rules for AI agents

- Never elevate. If something shows a UAC prompt, cancel it and use the per-user route described here.
- If company policy blocks a program (AppLocker, antivirus, "blocked by your administrator"), stop and tell the user. Do not work around it.
- Check what is already installed first, and skip those steps.
- Do steps 1 to 7 in order. Each code block says which shell it is for.
- PATH changes only reach newly started programs. Open a new shell after changing PATH, or use full paths.
- Download with `curl.exe`, as the blocks below do. On the original machine `Invoke-WebRequest` timed out on every site while `curl.exe` worked.
- Do not overwrite existing config without a backup. Step 5 makes one.
- Finish with step 7 and report any check that fails.

## Setup

### 1. Git for Windows

PowerShell:

```powershell
winget install --id Git.Git -e --scope user
```

No winget? Download the 64-bit installer from <https://gitforwindows.org> and run it normally (not as administrator). Install it to `%LOCALAPPDATA%\Programs\Git`.

### 2. Alacritty (portable)

Use the portable exe. The MSI, which is also what winget installs, has no per-user option.

PowerShell:

```powershell
$dir = "$env:LOCALAPPDATA\Alacritty"
$exe = "$dir\Alacritty-v0.17.0-portable.exe"
New-Item -ItemType Directory -Force $dir | Out-Null
curl.exe -fL -o $exe `
  https://github.com/alacritty/alacritty/releases/download/v0.17.0/Alacritty-v0.17.0-portable.exe

# Must print True
(Get-FileHash $exe).Hash -eq '5AD70DDC5C2A2BFE84084A2C4C73558E9360914F035A902D7A69277BE7249F1F'

# Start menu shortcut
$s = (New-Object -ComObject WScript.Shell).CreateShortcut("$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Alacritty.lnk")
$s.TargetPath = $exe
$s.Save()
```

To start it by typing its name, [add `%LOCALAPPDATA%\Alacritty` to your PATH](#adding-a-folder-to-your-path). The command is then the exe's file name, `Alacritty-v0.17.0-portable`.

The hash is for v0.17.0 only. For a newer version, change the version in the name and URL and skip the hash check.

### 3. psmux (tmux)

PowerShell:

```powershell
winget install --id marlocarlo.psmux -e --scope user
```

No winget? Download the `windows-x64.zip` from <https://github.com/psmux/psmux/releases>, extract it to a folder of your own, and [add that folder to your PATH](#adding-a-folder-to-your-path).

This config was written for psmux 3.4.0.

### 4. JetBrainsMono Nerd Font

By hand: download [JetBrainsMono.zip](https://github.com/ryanoasis/nerd-fonts/releases/latest/download/JetBrainsMono.zip), extract it, select the `JetBrainsMonoNerdFont-*.ttf` files, right-click and choose **Install** (not "Install for all users").

Or in PowerShell:

```powershell
$tmp = "$env:TEMP\JetBrainsMonoNF"
$fonts = "$env:LOCALAPPDATA\Microsoft\Windows\Fonts"
$key = 'HKCU:\Software\Microsoft\Windows NT\CurrentVersion\Fonts'
New-Item -ItemType Directory -Force $tmp, $fonts | Out-Null
if (-not (Test-Path $key)) { New-Item $key | Out-Null }
curl.exe -fL -o "$tmp\font.zip" `
  https://github.com/ryanoasis/nerd-fonts/releases/latest/download/JetBrainsMono.zip
Expand-Archive "$tmp\font.zip" "$tmp\files" -Force
Get-ChildItem "$tmp\files\JetBrainsMonoNerdFont-*.ttf" | ForEach-Object {
    Copy-Item $_.FullName $fonts -Force
    Set-ItemProperty $key "$($_.BaseName) (TrueType)" "$fonts\$($_.Name)"
}
```

After the PowerShell route, sign out and back in so programs can see the font.

### 5. Copy the config files

Open **Git Bash** (Start menu) and clone the repo. The `-c` option matters: Git for Windows normally converts files to Windows line endings, which bash cannot read.

```bash
git clone -c core.autocrlf=false https://github.com/A-Chughtai/win11-config-no-admin-rights.git
cd win11-config-no-admin-rights
```

Then run this from the repo folder, still in Git Bash. It backs up existing files as `<name>.bak-<date>` and fills in your own paths.

<!-- deploy:start -->
```bash
stamp=$(date +%Y%m%d-%H%M%S)
alacritty_dir="$(cygpath -u "$APPDATA")/alacritty"
mkdir -p ~/.config/git ~/bin "$alacritty_dir"

for f in ~/.bashrc ~/.bash_profile ~/.inputrc ~/.psmux.conf \
         ~/.config/git/git-prompt.sh "$alacritty_dir/alacritty.toml"; do
	[[ -f $f ]] && cp -p "$f" "$f.bak-$stamp"
done

# Used as they are (tr removes Windows line endings, if any)
tr -d '\r' <.bashrc >~/.bashrc
tr -d '\r' <git-prompt.sh >~/.config/git/git-prompt.sh

# Paths filled in: C:/... for psmux, C:\... for Alacritty
git_fwd=$(cygpath -m /); git_fwd=${git_fwd%/}
git_back=${git_fwd//\//\\}
home_back=$(cygpath -w ~)

tr -d '\r' <.psmux.conf |
	sed -E "s#C:/Users/[^/\"]+/AppData/Local/Programs/Git#$git_fwd#g" >~/.psmux.conf

tr -d '\r' <alacritty.toml |
	sed -E -e "s#C:\\\\Users\\\\[^\\\\']+\\\\AppData\\\\Local\\\\Programs\\\\Git#${git_back//\\/\\\\}#g" \
	       -e "s#^working_directory = .*#working_directory = '${home_back//\\/\\\\}'#" \
	>"$alacritty_dir/alacritty.toml"

# Alacritty starts a login shell, which reads .bash_profile instead of .bashrc
cat >~/.bash_profile <<'EOF'
# Login shells use the same settings.
[[ -f ~/.bashrc ]] && . ~/.bashrc
EOF

# Tab completion that ignores case, and history search on Up/Down
cat >~/.inputrc <<'EOF'
# Keep Git Bash's own key bindings.
$include /etc/inputrc

# Tab completion
set completion-ignore-case on
set completion-map-case on
set show-all-if-ambiguous on
set colored-stats on
set colored-completion-prefix on

# Type the start of a command, then Up/Down to find earlier ones like it.
"\e[A": history-search-backward
"\e[B": history-search-forward
"\eOA": history-search-backward
"\eOB": history-search-forward
EOF

# Check: every path shown must exist on this machine
grep -n 'C:' ~/.psmux.conf "$alacritty_dir/alacritty.toml"
```
<!-- deploy:end -->

### 6. Build fastfetch

This needs `g++`. If you already have one, skip to the build command.

**Get g++ (PowerShell).** This unpacks MSYS2 to `%LOCALAPPDATA%\msys64`. It is a large download; change `$root` to use another drive.

```powershell
$root = $env:LOCALAPPDATA
curl.exe -fL -o "$env:TEMP\msys2.sfx.exe" `
  https://repo.msys2.org/distrib/msys2-x86_64-latest.sfx.exe
& "$env:TEMP\msys2.sfx.exe" -y "-o$root" | Out-Null
$bash = "$root\msys64\usr\bin\bash.exe"
& $bash -lc 'pacman-key --init && pacman-key --populate msys2'   # signing keys
& $bash -lc 'pacman -Syu --noconfirm'     # may close itself when done
& $bash -lc 'pacman -Syu --noconfirm'     # finishes the update
& $bash -lc 'pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-gcc'
```

**Build (Git Bash, from the repo folder).** Change the first path if MSYS2 is somewhere else, for example `/d/msys64/ucrt64/bin`.

```bash
PATH="$(cygpath -u "$LOCALAPPDATA")/msys64/ucrt64/bin:$PATH" \
	g++ -O2 -static -o ~/bin/fastfetch.exe fastfetch.cpp
```

> **Antivirus:** a small, unsigned, freshly built exe can trigger a false alarm. Symantec Endpoint Protection quarantined test builds of this one as `Heur.AdvML.D`, a machine-learning guess rather than a known-malware match. If that happens, ask IT for an exception and show them `fastfetch.cpp`. Don't keep rebuilding it or try to hide it from the scanner. Everything else here works without fastfetch.

Git Bash finds `~/bin` by itself. To run `fastfetch` from PowerShell too, [add `%USERPROFILE%\bin` to your PATH](#adding-a-folder-to-your-path). The exe is static, so you can also copy it from another PC and skip this step.

### 7. Check that it works

Open Alacritty from the Start menu and run:

```bash
bash -n ~/.bashrc && bash -n ~/.config/git/git-prompt.sh && echo "bash files OK"
tmux -V                                   # tmux 3.4.0 / psmux 3.4.0
tmux new-session -d -s check && sleep 2
tmux display-message -p -t check '#{pane_current_command}'    # bash
tmux kill-session -t check
fastfetch
```

Then look for:

- [ ] Dark brown-grey Gruvbox background, and no config error in Alacritty
- [ ] A yellow folder path with an icon, and a green `❯` on the line below
- [ ] The branch name next to the path when you are inside a Git repo
- [ ] Icons in `fastfetch`, not empty boxes
- [ ] `tmux` opens and its panes run Git Bash

## Optional: Claude Code

Point Claude Code at this Git Bash (PowerShell, then restart Claude Code):

```powershell
[Environment]::SetEnvironmentVariable('CLAUDE_CODE_GIT_BASH_PATH', "$env:LOCALAPPDATA\Programs\Git\bin\bash.exe", 'User')
```

`alacritty.toml` already makes Shift+Enter insert a new line in Claude Code, inside and outside tmux.

## Adding a folder to your PATH

Press Win+R and run this. It opens the environment variable editor without asking for admin:

```
rundll32.exe sysdm.cpl,EditEnvironmentVariables
```

Edit `Path` in the top (user) list. The bottom (system) list needs admin, so leave it alone.

Or in PowerShell:

```powershell
$add = "$env:USERPROFILE\bin"
$path = [Environment]::GetEnvironmentVariable('Path', 'User')
if (($path -split ';') -notcontains $add) {
    [Environment]::SetEnvironmentVariable('Path', "$($path.TrimEnd(';'));$add", 'User')
}
```

Do not use `setx` for this: it cuts off long PATH values. Open a new terminal afterwards.

## Troubleshooting

| Problem | Fix |
|---|---|
| Alacritty: `VCRUNTIME140.dll` was not found | The usual fix, the Visual C++ Redistributable, needs admin. Instead, copy `vcruntime140.dll` (64-bit) next to the Alacritty exe. A per-user Python install has one in its folder. |
| Bash: `$'\r': command not found` | The file has Windows line endings. Run `sed -i 's/\r$//' <file>`. |
| Empty boxes instead of icons | The font is missing or not loaded. Repeat step 4, then sign out and back in. |
| Alacritty closes at once, or tmux panes don't start | A wrong Git path. Check the `C:` paths in `~/.psmux.conf` and `%APPDATA%\alacritty\alacritty.toml`. |
| A PowerShell download hangs or times out | Use `curl.exe -fL -o <file> <url>`, or download it in the browser. |
| `fastfetch.exe` disappears or says "Access is denied" | Probably antivirus. See the note in step 6. |
| pacman: `key ... is unknown` or `keyring is not writable` | The signing keys are missing. Run the `pacman-key` line in step 6 again. |
| `bash` opens WSL | Windows has its own `bash.exe`. That is why these configs use the full path to Git's. |
| `tmux` not found after installing | Open a new terminal so it picks up the new PATH. |
| Old prompt still showing | The file must be exactly `~/.config/git/git-prompt.sh`. Git Bash loads it from there. |

## Undo

Restore the `.bak-<date>` files, then delete `%LOCALAPPDATA%\Alacritty`, `%LOCALAPPDATA%\msys64` and `~/bin/fastfetch.exe`. Remove Git and psmux with `winget uninstall`.
