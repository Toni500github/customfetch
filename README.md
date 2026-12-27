<p align="center">
  <img src="assets/icons/logo.svg" width="22%"/>
</p>

<h2></h2> <!-- add a separating line -->

<p align="center">
    A modular information fetching tool (neofetch-like), focused on <b>performance</b> and <b>customizability</b>
</p>

<p align="center">
    <img src="https://img.shields.io/github/languages/top/Toni500github/customfetch?logo=cplusplusbuilder&label=" />
    <img src="https://img.shields.io/github/actions/workflow/status/Toni500github/customfetch/makefile.yml" />
    <img src="https://img.shields.io/badge/Standard-C%2B%2B20-success" />
</p>

<!--Currently supports Linux distros only. Android may be coming when stable release
<!-- Comment this because it's still in WIP for 3 weeks, no shit it won't work on some OSs
>[!NOTE]
>The goal is to be cross-platform, so maybe Android and MacOS support will come some day\
>but if you're using a UNIX OS, such as FreeBSD or MINIX, or those "obscure" OSs\
>then some, if not most, query infos won't probably work.\
>So you may want to relay to shell commands for quering\
>or maybe continue using neofetch/fastfetch if it still works great for you
-->

<!-- Looks fire on PC but ass on mobile fucking hell. too bad -->
<img align=left width=54% src="demo/nitch_catpan-style2.png" />
<img align=left width=54% src="demo/modern-simple.png"/>
<p align="right">
    <img align="top" width=43.22% src="demo/cbonsai.png" />
</p>
<img src="demo/pipeline-style.png" />

<h5 align="center">We can do even more than that</h5>
<img align="left" width="56.47%" src="demo/badapple.gif" alt="Bad Apple!! playing behind the system infos" />
<p align="right">
    <img align="top" width="41.03%" src="demo/cava.gif" alt="cava audio visualizer over the distro logo" />
    <img align="top" width="41.03%" src="demo/doom.gif" alt="DOOM being played in place of the logo" />
</p>
<img width="100%" src="demo/preview-snow.png" alt="A snowy city where everything is drawn from the system/external infos" />

<!-- Leaving this here for future, it's not as fire as the one above
| | |
|:-:|:-:|
| ![ss1](demo/modern-simple.png) | ![ss2](demo/pipeline-style.png) |
| ![ss3](demo/cbonsai.png) | ![ss4](demo/nitch_catpan-style2.png) |
-->

## It's all tags

Tags are the key feature of customfetch, and they're an **abstraction**: a tag says what to show and hides where it comes
from. `$<ram>` asks the system, `$(date)` runs a command and `$<doom.row(1)>` asks a plugin, but they all work the same
way both in the layout and ASCII logo, and you can also nest tags inside of them.

That's what the showcases above are, text files with tags in them.

| Showcase   | A piece of it                                            | What it does                                                                    |
| ---------- | -------------------------------------------------------- | ------------------------------------------------------------------------------- |
| Bad Apple  | `$<apple.row(7)>$<apple.row(7).text($<os.name>).at(17)>` | Draws a row of the video, with the OS name over it                              |
| cava       | `$<cava.row(1).art(${red}./${magenta}o${blue}.)>`        | Lights up a line of the distro's logo with the music                            |
| DOOM       | `$<doom.row(1)>`                                         | Draws a row of the game. The whole logo file is this line repeated for each row |
| Snowy city | `$[$<ram.used.perc.raw>,>=,50,${lit},${unlit}]`          | Turns on the lights of a floor when at least half of the RAM is used            |

customfetch itself knows nothing about videos, music or games. `apple`, `cava` and `doom` are modules of small plugins
made for these showcases, and all it gets from them is the text to put in place of their tags. The lights of the city
don't even need one, `$<ram>` and `$[]` are built in.

See the [tag syntax](#tag-syntax) for all of them, and [plugins](#plugins) on how to make your own.

## Key Features

- Tags for everything - system infos, commands, colors, conditions and plugins, in both the layout and the logo
- Super lightweight with no required dependencies
- Easy to configure with auto-generated, well-commented config files
- Plugin system for extending beyond system info (weather, GitHub, APIs, etc.)
- Live mode for continuous updates

## Quick Start

After [installing](#installation) customfetch, simply run:

```bash
customfetch
```

On first run, customfetch automatically creates a config file `~/.config/customfetch/config.toml` (or `$XDG_CONFIG_HOME/customfetch/config.toml` if set) with helpful comments explaining every option.

**Useful commands to get started:**

| Command                                                                                        | Description                                                           |
| ---------------------------------------------------------------------------------------------- | --------------------------------------------------------------------- |
| `customfetch`                                                                                  | Run with default/current config                                       |
| `customfetch -w`                                                                               | Show comprehensive guide on tags, colors, and syntax                  |
| `customfetch -l`                                                                               | List all available modules (including from plugins)                   |
| `customfetch --gen-config <path>`                                                              | Regenerate the default config file (if to a path)                     |
| `customfetch -h`                                                                               | Show all CLI arguments                                                |
| `customfetch -C /path/to/config.toml`                                                          | Use a custom config file                                              |
| `customfetch -n`                                                                               | Disable logo display                                                  |
| `customfetch -N`                                                                               | Disable all colors                                                    |
| `customfetch -d NAME`                                                                          | Use a specific distro logo                                            |
| `customfetch -s PATH`                                                                          | Use a custom ASCII art file                                           |
| `customfetch -I PATH -i kitty`                                                                 | Show an image instead of the ASCII art (`-i` can be `kitty` or `viu`) |
| `customfetch -n -N -m "\$<gpu>" -m "\$<cpu>"`                                                  | Display only CPU and GPU info, no logo, no colors                     |
| `customfetch -m "\${cyan}Kernel\${0}: \$<os.kernel>" -m "\${green}Uptime\${0}: \$<os.uptime>"` | Quick system check with custom formatting in the terminal             |
| `customfetch --live-mode`                                                                      | Update display every second                                           |

## Dependencies

Customfetch has **no required dependencies** to run.

**Optional packages**, loaded at runtime if they're installed (for faster system queries):

- `libgio` (GLib) - Read the GTK theme settings faster than with the `gsettings` command
- `libxfce4util` - Query XFCE4 version faster
- `wayland-client` - Get Wayland compositor info faster

**To compile from source** you need a **C++20** compiler and CMake 3.15 or newer.
On Linux you also need `pkg-config` and the headers of GLib and wayland-client:

- Debian / Ubuntu: `pkg-config libglib2.0-dev libwayland-dev`
- Arch: `pkgconf glib2 wayland`
- Nix: run `nix develop`

## Installation

### Debian / Ubuntu

Grab the latest `.deb` file from the [releases page](https://github.com/Toni500github/customfetch/releases/latest).

### Arch (AUR)

```bash
# Binary (stable)
yay -S customfetch-bin

# Compile from source (stable)
yay -S customfetch

# Unstable / git versions
yay -S customfetch-git
```

### Nix

```bash
# Try it without installing
nix run github:Toni500github/customfetch

# Install it in your profile
nix profile install github:Toni500github/customfetch
```

On NixOS, add `github:Toni500github/customfetch` to your flake's inputs and
`inputs.customfetch.packages.${pkgs.stdenv.hostPlatform.system}.default` to `environment.systemPackages`.

### Manual installation (for other distros)

Download the `.tar.gz` from [releases](https://github.com/Toni500github/customfetch/releases/latest).  
It includes a `/usr` folder so you can install it manually or through your package manager.

### Android widget

Moved to its own repo:
https://github.com/Toni500github/customfetch-android-app

### Build from source

```bash
git clone --depth=1 https://github.com/Toni500github/customfetch
cd customfetch

# release build in build/release (DEBUG=1 for a debug one, DISABLE_PLUGINS=1 for one without plugins and cufetchpm)
make
sudo make install
```

## Configuration

### Example config

Here's an example config and its output:

![image](demo/demo.png)

```toml
[config]

# The array for displaying the system/fetched infos
layout = [
    "$<title>",
    "$<title.sep>",
    "${auto}OS${0}: $<os.name> $<system.arch>",
    "${auto}Host${0}: $<system.host>",
    "${auto}Kernel${0}: $<os.kernel>",
    "${auto}Uptime${0}: $<os.uptime>",
    "${auto}Terminal${0}: $<user.terminal>",
    "${auto}Shell${0}: $<user.shell>",
    "${auto}Packages${0}: $<os.pkgs>",
    "${auto}Theme${0}: $<theme.gtk.all.name>",
    "${auto}Icons${0}: $<theme.gtk.all.icon>",
    "${auto}Font${0}: $<theme.gtk.all.font>",
    "${auto}Cursor${0}: $<theme.cursor>",
    "${auto}WM${0}: $<user.wm>",
    "${auto}DE${0}: $<user.de>",
    "$<auto.disk>",
    "${auto}Swap${0}: $<swap>",
    "${auto}CPU${0}: $<cpu>",
    "${auto}GPU${0}: $<gpu>",
    "${auto}RAM${0}: $<ram>",
    "",
    "$<colors>", # normal colors palette
    "$<colors.light>" # light colors palette
]
```

### Tag Syntax

Tags work the same in the layout and in the ASCII art, and can be [nested](#its-all-tags). Here's a quick reference:

| Tag                   | Description                                                                           | Example                                                                    |
| --------------------- | ------------------------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| `$<module.submodule>` | Print info from a module                                                              | `$<cpu>`, `$<ram.used>`, `$<os.kernel.version>`                            |
| `${color}`            | Set text color                                                                        | `${red}`, `${#ff5500}`                                                     |
| `$(command)`          | Run a shell command                                                                   | `$(date +%H:%M)`, `$(!cbonsai)`                                            |
| `$[a,op,b,then,else]` | Conditional output. `op` is `==` or `!=` for text, `<`, `<=`, `>` or `>=` for numbers | `$[$<os.name.id>,==,arch,btw,]`, `$[$<ram.used.perc.raw>,>=,80,full,fine]` |
| `$%value,total%`      | Colored percentage                                                                    | `$%$<ram.used(MiB)>,$<ram.total(MiB)>%`                                    |

> [!NOTE]
>
> - Use `$(!command)` (with `!`) in ASCII art to keep the command's output out of the line's width
> - Use `!` in the begin of the `$%%` for inverting red and green
> - Run `customfetch -w` for the complete syntax reference with all color modifiers and advanced examples

### Colors and formatting

Colors can be specified as:

- **Named colors**: `${red}`, `${green}`, `${cyan}`, `${auto}` (matches logo colors), `${auto2}`, `${auto3}`...
- **Hex colors**: `${#ff5500}`
- **ANSI escapes**: `${\\e[1;33m}` (e.g., bold yellow). The tag eats one backslash, so that's the form for `-m` and ASCII art files; in the config's layout write `"${\e[1;33m}"` (TOML turns `\e` into the escape character) or `'${\\e[1;33m}'`. A `[colors]` value or `--color` isn't a tag, so `"\e[1;33m"` is enough there
- **Reset**: `${0}` (normal reset), `${1}` (bold reset)

**Text modifiers** (before a hex color, or before a color name followed by `:`, as in `${u:red}`):

| Modifier | Effect           | Example       |
| -------- | ---------------- | ------------- |
| `!`      | Bold             | `${!#ff0000}` |
| `u`      | Underline        | `${u#00ff00}` |
| `i`      | Italic           | `${i#0000ff}` |
| `s`      | Strikethrough    | `${s#888888}` |
| `l`      | Blink            | `${l#ff00ff}` |
| `b`      | Background color | `${b#222222}` |

**Combining modifiers:** `${!u#ff0000}` (bold + underlined red)

## Plugins

Plugins extend customfetch beyond system information — fetch weather, GitHub stats, API data, and more.

### Installing plugins

Use `cufetchpm` to install plugins from repositories:

```bash
cufetchpm install https://github.com/Toni500github/customfetch-plugin-github
```

After installing, run `customfetch -l` to see newly available modules from the plugin.

### Managing plugins

```bash
cufetchpm list                    # List installed plugins
cufetchpm enable <repo/plugin>    # Enable a plugin
cufetchpm disable <repo/plugin>   # Disable a plugin
cufetchpm uninstall <repo>        # Remove a plugin repository
cufetchpm update                  # Pull and rebuild every repository
```

See `cufetchpm --help` for all options.

### Writing your own plugins

Plugins are shared libraries (`.so` files) that register custom modules.
See the [plugin development guide](https://github.com/Toni500github/customfetch/blob/main/docs/build-plugin.md) to create your own.

## Star History

<a href="https://www.star-history.com/#Toni500github/customfetch&Date">
 <picture>
   <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/svg?repos=Toni500github/customfetch&type=Date&theme=dark" />
   <source media="(prefers-color-scheme: light)" srcset="https://api.star-history.com/svg?repos=Toni500github/customfetch&type=Date" />
   <img alt="Star History Chart" src="https://api.star-history.com/svg?repos=Toni500github/customfetch&type=Date" />
 </picture>
</a>

# Thanks

I would like to thanks:

- my best-friend [BurntRanch](https://github.com/BurntRanch/),\
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;For helping me initialize this project and motivate me to keep going\
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;And also for making my customizability idea come true with the first prototype of the parser.

- [saberr26](https://github.com/saberr26), \
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;For making the project logo

- the Better C++ [discord server](https://discord.gg/uSzTjkXtAM), \
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;For helping me improving the codebase and helping me with any issues I got,\
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;And also for being patient with me XD

- [fastfetch](https://github.com/fastfetch-cli/fastfetch/) and [neofetch](https://github.com/dylanaraps/neofetch),\
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;For inspiring this project

- [{fmt}](https://github.com/fmtlib/fmt) and [toml++](https://github.com/marzer/tomlplusplus) libraries\
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Our favorite libraries that me and BurntRanch uses

- this string switch-case [library](https://github.com/xroche/stringswitch), \
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Really amazing, thanks for making this

![meme.png](demo/meme.png)
