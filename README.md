<p align="center">
  <img src="assets/icons/logo.svg" width="22%" alt="customfetch logo"/>
</p>

<h1 align="center">customfetch</h1>

<p align="center">
    A modular information fetching tool (neofetch-like), focused on <b>performance</b> and <b>customizability</b>
</p>

<p align="center">
    <img src="https://img.shields.io/github/languages/top/Toni500github/customfetch?logo=cplusplusbuilder&label=" alt="Main programming language" />
    <img src="https://img.shields.io/github/actions/workflow/status/Toni500github/customfetch/tests.yml?label=tests" alt="Test status" />
    <img src="https://img.shields.io/badge/Standard-C%2B%2B20-success" alt="C++20" />
</p>

<h4 align="center">
  <a href="#installation">Install</a> |
  <a href="#quick-start">Quick start</a> |
  <a href="#configuration">Configure</a> |
  <a href="#tag-syntax">Tags</a> |
  <a href="#plugins">Plugins</a> |
  <a href="#get-help">Get help</a>
</h4>

<!--Currently supports Linux distros only. Android may be coming when stable release
<!-- Comment this because it's still in WIP for 3 weeks, no shit it won't work on some OSs
>[!NOTE]
>The goal is to be cross-platform, so maybe Android and MacOS support will come some day\
>but if you're using a UNIX OS, such as FreeBSD or MINIX, or those "obscure" OSs\
>then some, if not most, query infos won't probably work.\
>So you may want to relay to shell commands for quering\
>or maybe continue using neofetch/fastfetch if it still works great for you
-->

<!-- alt text is for when an image failed to load and for screen readers -->
<!-- Looks fire on PC but ass on mobile fucking hell. too bad -->
<img align=left width=54% src="demo/nitch_catpan-style2.png" alt="Colored icons and labels in a box, under the distro name as big rainbow text" />
<img align=left width=54% src="demo/modern-simple.png" alt="Hardware and software information in two boxes, next to a small Arch Linux logo" />
<p align="right">
    <img align="top" width=43.22% src="demo/cbonsai.png" alt="A bonsai tree drawn by cbonsai in place of the logo, above the system information" />
</p>
<img src="demo/pipeline-style.png" alt="System information connected by colored lines and arrows, like a diagram" />

<h5 align="center">We can do even <ins>more</ins> than that</h5>
<img align="left" width="56.47%" src="demo/badapple.gif" alt="Bad Apple!! playing behind the system information" />
<p align="right">
    <img align="top" width="41.03%" src="demo/cava.gif" alt="cava audio visualizer over the distro logo" />
    <img align="top" width="41.03%" src="demo/doom.gif" alt="DOOM being played in place of the logo" />
</p>
<img width="100%" src="demo/preview-snow.png" alt="A snowy city where everything is drawn from information about the system and from the internet" />

<!-- Leaving this here for future, it's not as fire as the one above
| | |
|:-:|:-:|
| ![ss1](demo/modern-simple.png) | ![ss2](demo/pipeline-style.png) |
| ![ss3](demo/cbonsai.png) | ![ss4](demo/nitch_catpan-style2.png) |
-->

## It's all tags

The showcases above are text files with **tags** in them. A tag is a short code that customfetch replaces with
something else:

- `$<ram>` becomes your RAM usage
- `$(date)` becomes the output of the `date` command
- `${red}` makes the text after it red
- `$<doom.row(1)>` becomes the text that a plugin returns

You write what you want to see, and customfetch finds out where to get it. Tags work the same way in the layout (the
lines of information) and in the logo. You can also put tags inside other tags.

Here is a piece of each of the last four showcases:

| Showcase   | A piece of it                                            | What it does                                                                    |
| ---------- | -------------------------------------------------------- | ------------------------------------------------------------------------------- |
| Bad Apple  | `$<apple.row(7)>$<apple.row(7).text($<os.name>).at(17)>` | Draws a row of the video, with the OS name over it                              |
| cava       | `$<cava.row(1).art(${red}./${magenta}o${blue}.)>`        | Lights up a line of the distro's logo with the music                            |
| DOOM       | `$<doom.row(1)>`                                         | Draws a row of the game. The logo file is only this line, repeated for each row |
| Snowy city | `$[$<ram.used.perc.raw>,>=,50,${lit},${unlit}]`          | Turns on the lights of a floor when at least half of the RAM is used            |

customfetch itself knows nothing about videos, music or games. Small plugins made for these showcases add the `apple`,
`cava` and `doom` modules, and customfetch only shows the text they return. The lights of the city don't need a plugin,
because `$<ram>` and `$[]` are built in.

To learn more, see the [tag syntax](#tag-syntax) and how to [write your own plugin](#write-your-own-plugin).

## Key features

- Use tags for system information, commands, colors, conditions and plugins, in both the layout and the logo.
- Run customfetch without installing anything else. It has no required dependencies.
- Easy to configure with a single auto-generated, well-commented config file
- Add plugins to show other things, such as the weather or a GitHub profile.
- Turn on live mode to keep the information up to date.

customfetch runs on Linux, and on Android in [Termux](https://termux.dev). macOS support is in progress.

## Installation

### Debian and Ubuntu

You need Debian 12, Ubuntu 22.04 or a newer version.

1. Download the `.deb` file from the [latest release](https://github.com/Toni500github/customfetch/releases/latest).
2. Install it from the folder you downloaded it to:

   ```bash
   sudo apt install ./customfetch_*.deb
   ```

### Arch Linux (AUR)

Install **one** of these packages:

```bash
yay -S customfetch-bin   # latest release, already compiled
yay -S customfetch       # latest release, compiled on your computer
yay -S customfetch-git   # newest changes, may be unstable
```

### Nix

```bash
# Try it without installing
nix run github:Toni500github/customfetch

# Install it in your profile
nix profile install github:Toni500github/customfetch
```

On NixOS, you can also add it to your system configuration:

1. Add `github:Toni500github/customfetch` to the inputs of your flake.
2. Add `inputs.customfetch.packages.${pkgs.stdenv.hostPlatform.system}.default` to `environment.systemPackages`.

### Other Linux distributions

1. Download the Linux `.tar.gz` file from the
   [latest release](https://github.com/Toni500github/customfetch/releases/latest).
2. Extract it, then copy the contents of its `usr` folder into `/usr`:

   ```bash
   tar -xzf customfetch-linux-*.tar.gz
   sudo cp -r usr/. /usr/
   ```

### Android

In Termux, [build customfetch from source](#build-from-source).
<!--
The home screen widget is a separate app, in the
[customfetch-android-app](https://github.com/Toni500github/customfetch-android-app) repository.
-->

### Build from source

1. Install CMake and a C++20 compiler. On Linux, you also need `pkg-config` and the headers of GLib and
   wayland-client:

   | System            | Command                                                                               |
   | ----------------- | ------------------------------------------------------------------------------------- |
   | Debian and Ubuntu | `sudo apt install git build-essential cmake pkg-config libglib2.0-dev libwayland-dev` |
   | Arch Linux        | `sudo pacman -S --needed git base-devel cmake glib2 wayland`                          |
   | Termux            | `pkg install git clang cmake make`                                                    |
   | Nix               | `nix develop`                                                                         |

2. Download the source code and build it:

   ```bash
   git clone --depth=1 https://github.com/Toni500github/customfetch
   cd customfetch
   make
   ```

3. Install it. In Termux, leave out `sudo`:

   ```bash
   sudo make install
   ```

To remove it later, run `sudo make uninstall` in the same folder.

You can add these options to `make`, which you should add the same to `make install` and `make uninstall`:
- `DISABLE_PLUGINS=1` builds customfetch without plugins and without `cufetchpm`, the plugin manager.
- `DEBUG=1` makes a debug build, in `build/debug` instead of `build/release`.

### Optional libraries

customfetch works without these libraries, but it's faster at some things if you have them:

| Library             | What it speeds up                              |
| ------------------- | ---------------------------------------------- |
| `libgio` (in GLib)  | Reading your GTK theme, icons, font and cursor |
| `libwayland-client` | Finding your window manager on Wayland         |
| `libxfce4util`      | Reading the version of Xfce                    |

## Quick start

The first time it runs, it creates your config file at `$XDG_CONFIG_HOME/customfetch/config.toml`, or `~/.config/customfetch/config.toml`.
Edit this file to change what customfetch shows, as explained in [Configuration](#configuration).

Other useful commands:

| To do this                          | Run this                                                                                  |
| ----------------------------------- | ----------------------------------------------------------------------------------------- |
| Learn how to use every tag          | `customfetch -w`                                                                          |
| List all modules, also from plugins | `customfetch -l`                                                                          |
| List all command line options       | `customfetch -h`                                                                          |
| Hide the logo                       | `customfetch -n`                                                                          |
| Turn off colors                     | `customfetch -N`                                                                          |
| Show the logo of another distro     | `customfetch -d debian`                                                                   |
| Use your own ASCII art as the logo  | `customfetch -s /path/to/art.txt`                                                         |
| Use an image as the logo            | `customfetch -I /path/to/image.png -i kitty` (or `-i viu`)                                |
| Show only the GPU and the CPU       | `customfetch -n -N -m '$<gpu>' -m '$<cpu>'`                                               |
| Show your own lines, with colors    | `customfetch -m '${cyan}Kernel${0}: $<os.kernel>' -m '${green}Uptime${0}: $<os.uptime>'`  |
| Update the information every second | `customfetch --live-mode` (press Ctrl+C to stop)                                          |
| Use another config file             | `customfetch -C /path/to/config.toml`                                                     |
| Change a config option for one run  | `customfetch -O byte-units=si`                                                            |
| Create a new default config file    | `customfetch --gen-config /path/to/config.toml`. Without a path, it asks to replace yours |

> [!TIP]
> Put tags in single quotes, as in `'$<cpu>'`. In double quotes, your shell tries to read the `$` itself.

## Configuration

### Example config

The `layout` option in your config file is the list of lines to show. Each line is text with tags in it. For example,
`"${auto}OS${0}: $<os.name>"` has three tags:

- `${auto}` starts a color, taken from the ASCII logo
- `${0}` resets the color
- `$<os.name>` becomes the name of your OS

Here is a full layout:

```toml
[config]
layout = [
    "$<title>",
    "$<title.sep>",
    "${auto}OS${0}: $<os.name> $<system.arch>",
    "${auto}Host${0}: $<system.host>",
    "${auto}Kernel${0}: $<os.kernel>",
    "${auto}Init${0}: $<os.initsys>",
    "${auto}Uptime${0}: $<os.uptime>",
    "${auto}Terminal${0}: $<user.terminal>",
    "${auto}Shell${0}: $<user.shell>",
    "${auto}Packages${0}: $<os.pkgs>",
    "${auto}Theme${0}: $<theme.gtk.all.name>",
    "${auto}Icons${0}: $<theme.gtk.all.icon>",
    "${auto}Fonts${0}: $<theme.gtk.all.font>",
    "${auto}Cursor${0}: $<theme.cursor>",
    "${auto}WM${0}: $<user.wm>",
    "${auto}DE${0}: $<user.de>",
    "$<auto.disk>", # one line for each disk
    "${auto}Swap${0}: $<swap>",
    "${auto}CPU${0}: $<cpu>",
    "${auto}GPU${0}: $<gpu>",
    "${auto}RAM${0}: $<ram>",
    "",
    "$<colors>", # the normal colors of your terminal
    "$<colors.light>" # the light colors of your terminal
]
```

It shows something like this:

![demo](demo/demo.png)

If customfetch can't find the information for a line, it hides the line. That's why there is no `DE` line in the
screenshot, which was taken without a desktop environment.

There are more configs to start from in the [examples](examples) folder.

### Tag syntax

| Tag                   | What it does                                                           | Examples                                                                   |
| --------------------- | ---------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| `$<module>`           | Shows information from a module                                        | `$<cpu>`, `$<ram.used>`, `$<os.kernel.version>`                            |
| `${color}`            | Changes the color or style of the text after it                        | `${red}`, `${#ff5500}`                                                     |
| `$(command)`          | Runs a shell command and shows its output                              | `$(date +%H:%M)`, `$(!cbonsai -p)`                                         |
| `$[a,op,b,then,else]` | Compares `a` with `b`. Shows `then` if it's true, `else` if it isn't   | `$[$<os.name.id>,==,arch,btw,]`, `$[$<ram.used.perc.raw>,>=,80,full,fine]` |
| `$%value,total%`      | Shows a percentage, green when it's low and red when it's high         | `$%$<ram.used(MiB)>,$<ram.total(MiB)>%`                                    |

More about some of them:

- **Conditions:** to compare text, replace `op` with `==` or `!=`. To compare numbers, use `<`, `<=`, `>` or `>=`. These
  need plain numbers, such as the ones from the `.raw` modules. A module that finds nothing is empty text, so
  `$[$<battery>,==,,No battery,$<battery>]` tells you when there's no battery.
- **Percentages:** to make low values red and high values green, thus invert bad/good colors, add a `!` as in `$%!value,total%`.
- **Commands in ASCII art:** add a `!`, as in `$(!command)`, to leave the output of the command out of the line's width.

For everything that tags can do, run `customfetch -w`.

### Colors and text styles

You can write a color in these ways:

| Color               | Examples                          | Notes                                                                          |
| ------------------- | --------------------------------- | ------------------------------------------------------------------------------ |
| A name              | `${red}`, `${cyan}`               | You can change the names and add your own in `[colors]`, in your config file   |
| A color of the logo | `${auto}`, `${auto2}`, `${auto3}` | `${auto}` is the first color in the logo's file, `${auto2}` the second, etc.   |
| A hex color         | `${#ff5500}`                      |                                                                                |
| An ANSI escape      | `${\\e[1;33m}`                    | This one is bold yellow. See [how to write it](#ansi-escapes)                  |
| Back to normal      | `${0}`, `${1}`                    | `${0}` removes all colors and styles. `${1}` does the same, then turns on bold |

To change the style of the text, prefix one or more of these letters:

| Letter | Style            |
| ------ | ---------------- |
| `!`    | Bold             |
| `u`    | Underline        |
| `i`    | Italic           |
| `s`    | Strikethrough    |
| `l`    | Blink            |
| `b`    | Background color |

For example, `${!u#ff0000}` is bold, underlined and red. For using them with a config color use `:` like
`${!u:red}`

#### ANSI escapes

The number of backslashes depends on where you write the escape:

| Where                   | What to write                       |
| ----------------------- | ----------------------------------- |
| In `-m` or in ASCII art | `${\\e[1;33m}`                      |
| In the `layout`         | `"${\e[1;33m}"` or `'${\\e[1;33m}'` |
| In `[colors]`           | `"\e[1;33m"`                        |
| In `--color`            | `--color 'name=\e[1;33m'`           |

## Plugins

Plugins add new modules to customfetch, so that it can show more than system information. For example, a plugin can show
the weather, your GitHub profile or data from a website.

> [!WARNING]
> Plugins are programs (techinically libraries) that run on your computer. Only install plugins from people you trust.

### Install a plugin

Use `cufetchpm`, the plugin manager that comes with customfetch. It needs `git`. Some plugins need
other packages too, and `cufetchpm` lists them before it builds the plugin.

```bash
cufetchpm install https://github.com/Toni500github/customfetch-plugin-github
```

Then run `customfetch -l` to see the modules that the plugin added.

### Manage your plugins

A repository can have more than one plugin. You enable and disable each plugin, but you update and uninstall the whole
repository.

```bash
cufetchpm list                       # list the installed plugins
cufetchpm disable <repo>/<plugin>    # turn off a plugin
cufetchpm enable <repo>/<plugin>     # turn it on again
cufetchpm update                     # update all repositories
cufetchpm uninstall <repo>           # remove a repository and its plugins
```

For all commands, run `cufetchpm --help`.

### Write your own plugin

A plugin is a shared library (a `.so` file on Linux), written in C++. To make one, follow the
[plugin development guide](docs/build-plugin.md).

## Get help

- To learn about tags, run `customfetch -w`.
- To learn about the command line options, run `man customfetch`.
- To report a problem or ask for a feature, [open an issue](https://github.com/Toni500github/customfetch/issues). For a
  problem, include the output of `customfetch -V`.

## Star history

<a href="https://www.star-history.com/#Toni500github/customfetch&Date">
 <picture>
   <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/svg?repos=Toni500github/customfetch&type=Date&theme=dark" />
   <source media="(prefers-color-scheme: light)" srcset="https://api.star-history.com/svg?repos=Toni500github/customfetch&type=Date" />
   <img alt="Star History Chart" src="https://api.star-history.com/svg?repos=Toni500github/customfetch&type=Date" />
 </picture>
</a>

## Thanks

I would like to thank:

- My best friend [BurntRanch](https://github.com/BurntRanch/), for helping me start this project and motivating me to
  keep going, and for making my idea of customizability come true with the first prototype of the parser
- [saberr26](https://github.com/saberr26), for making the project logo
- The Better C++ [Discord server](https://discord.gg/uSzTjkXtAM), for helping me improve the code and fix my problems,
  and for being patient with me XD
- [fastfetch](https://github.com/fastfetch-cli/fastfetch/) and [neofetch](https://github.com/dylanaraps/neofetch), for
  inspiring this project
- [{fmt}](https://github.com/fmtlib/fmt) and [toml++](https://github.com/marzer/tomlplusplus), the favorite libraries of
  BurntRanch and me
- This string switch-case [library](https://github.com/xroche/stringswitch), which is really amazing

![a meme](demo/meme.png)

## License

customfetch is released under the [BSD 3-Clause License](LICENSE).
