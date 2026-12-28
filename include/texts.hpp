/*
 * Copyright 2025 Toni500git
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 * disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 * following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 * products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS” AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#ifndef _TEXTS_HPP_
#define _TEXTS_HPP_

// Help texts and default file templates

#include <string_view>

// cufetchpm
inline constexpr std::string_view cufetchpm_help = (R"(Usage: cufetchpm <COMMAND> [OPTIONS]...
Manage plugins for customfetch.

Terms:
    REPO:
        - With install: a Git repository, either URL or local path, both containing plugins and a 'cufetchpm.toml' manifest.
        - With enable OR disable: the name of a repository already installed (as listed with 'cufetchpm list').

Examples:
    Install a plugin repository from GitHub:
        cufetchpm install https://github.com/Toni500github/customfetch-plugin-github
    Disable a plugin from an installed repository:
        cufetchpm disable customfetch-plugin-github/github-user-fetch
    Uninstall an entire plugin repository:
        cufetchpm uninstall customfetch-plugin-github

Commands:
    help <COMMAND>                     Show help for a specific command.
    install [OPTIONS] <REPO(s)>...     Install one or more plugin repository from a Git repo or local path.
    uninstall <REPO(s)>...             Uninstall one or more installed plugin repository.
    enable <REPO/PLUGIN>...            Enable one or more plugins from an installed repository.
    disable <REPO/PLUGIN>...           Disable one or more plugins from an installed repository.
    list                               Show all plugins installed via state.toml.
    update                             Update and upgrade all repositories
    gen-manifest                       Generate a template 'cufetchpm.toml' file.

Global options:
    -h, --help          Show this help message.
    -V, --version       Show version and build information.

)");

inline constexpr std::string_view cufetchpm_help_install = (R"(Usage: cufetchpm install [OPTIONS] <REPO>...

Install one or more plugin repositories. If a given argument exists on disk,
it is treated as a local directory. Otherwise, it is treated as a Git
repository URL and will be cloned.

All plugins found within the repository will be installed.

Options:
    -f, --force        Force installation, even if already installed.
    -y, --yes          Don't ask for confirmation.
    -h, --help         Show help for this command.
)");

inline constexpr std::string_view cufetchpm_help_list = (R"(Usage: cufetchpm list [options]
List all installed plugins.

Options:
    -v, --verbose      Show detailed plugin information.
    -h, --help         Show help for this command.
)");

// customfetch
inline constexpr std::string_view customfetch_help = (R"(Usage: customfetch [OPTIONS]...
A command-line and Android widget system information tool (like neofetch) focused on customizability and performance.

NOTE: Every option of the config file can be set with -O, e.g. "-O wrap-lines=true" or "-O logo-padding-top=2".

GENERAL OPTIONS:
    -h, --help                  Print this help menu.
    -V, --version               Print version and other infos about the build.
    --debug [<BOOL>]            Print debug messages, also the ones from plugins.
                                BOOL is "true", 1 or "enable" (the default), or "false", 0 or "disable".
    -C, --config <PATH>         Path to the config file (default: ~/.config/customfetch/config.toml).

    --gen-config [<PATH>]       Generate default config file. If PATH is omitted, saves to default location.
                                Prompts before overwriting.

LOGO OPTIONS:
    The last of -s, -I, -d and -n picks the logo, so a script's default can be replaced by a later one.
    -n, --no-logo               Disable logo display.
    -L, --logo-only             Print only the logo (skip layout completely).
    -s, --ascii-logo <PATH>     Path to custom ASCII art file, or "os" for the distro's.
    -I, --image-logo <PATH>     Image to show instead of the ASCII art, which still gives ${auto} its colors.
    -i, --image-backend <NAME>  Image backend for an image logo ("kitty" or "viu").

    -a, --ascii-logo-variant <VARIANT>
                                Variant of the distro's ASCII art ("small", "old", "retro", or empty for the regular).
                                Example: "-d arch -a old" looks for "arch_old.txt", else shows "arch.txt".

    -D, --data-dir <PATH>       Path to data directory containing "ascii/" subfolder with distro logos.
    -d, --distro <NAME>         Use a custom distro logo (case-insensitive, e.g., "windows 11" or "ArCh").
                                With an image logo, the image stays and ${auto} takes this distro's colors.
    -p, --logo-position <POS>   Logo position: "left" (default), "top", or "bottom".
    -o, --offset <NUM[%]>       Spaces between logo and layout (default: 5).
                                Can also be a percentage of the terminal width, e.g. "20%".

LAYOUT & FORMATTING:
    -m, --layout-line <STRING>  Override config layout with custom line(s).
                                Example: `-m "${auto}OS${0}: $<os.name>" -m "${auto}CPU${0}: $<cpu>"`.

    -N, --no-color              Disable all colors (useful for pipes/scripts).

CONFIG:
    -O, --override <NAME=VALUE> Override a config value. Syntax: "name=value" (no spaces around "=").
                                The value is read as the option's type, so quotes are optional.
                                An array is written as in TOML: 'layout=["$<cpu>", "$<ram>"]'.
                                Example: "auto.disk.fmt=Disk(%1): %6".
                                Note: Names without dots (e.g., "wrap-lines") gets auto-appended to "config.".

    --color <NAME=VALUE>        Set a color name, as in [colors]. Syntax: "name=value" (no spaces around "=").
                                Example: "--color magenta=#FF00FF".

    --no-commands               Fail instead of running a command tag $().
                                This is a safety measure for preventing malicious code to be executed because you didn't want to check the config first.

INFORMATIONAL:
    -l, --list-modules          List all available modules for the module tag (e.g., $<cpu> or $<os.name>).
    -w, --how-it-works          Explain tags and general customization.
    --list-logos                List available ASCII logos in --data-dir.

LIVE MODE:
    --live-mode [<MS>]          Redraw every <MS> milliseconds (default: 1000). Press Ctrl+C to exit.
                                With 0 it prints once.

EXAMPLES:
    1. Minimal output with default logo:
       customfetch --no-color

    2. Custom distro logo with live updates:
       customfetch --distro "arch" --live-mode 500

    3. Override layout and colors:
       customfetch -m "${magenta}OS${0}: $<os.name>" --color "magenta=#FF00FF"

For details, see `man customfetch` or run `--how-it-works`.
)");

constexpr std::string_view explain_customfetch = (R"(
customfetch is designed for super customizability, allowing users to display fetched information the way they want.
The layout and logo is controlled through special tags that can output fetched infos, execute commands, apply conditional logic, add colors, and calculate percentages with some colors.

Tag References:
1. Module Tag ($<>)
    Retrieves fetched information from modules.
    Information can be from installed plugins or builtin system-information fetching.

    Syntax: $<module>, $<module.submodule>, $<module.submodule.submodule>...

    Some modules take an argument in parentheses after their name, and some need one.
    The submodules of a module read its argument too.
    Sizes with a unit as argument and temperatures with one as submodule are plain numbers, to use in other tags.
    Percentages and the uptime (in seconds) have a `.raw` submodule for that.
    Names that are shortened or prettified have a `.full` submodule with the original.

    Examples:
    - $<user.name>          # Shows login username
    - $<os.kernel.name>     # Shows kernel name only
    - $<ram>                # Shows formatted RAM usage
    - $<ram.used(GiB)>      # Shows used RAM in GiB, as a plain number: 2.81000
    - $<cpu.temp.C>         # Shows the CPU temperature in Celsius, as a plain number: 40.62 instead of 40.62°C
    - $<ram.used.perc.raw>  # Shows the percentage of used RAM as a plain number: 17.69 instead of 17.69%
    - $<gpu.name.full>      # Shows TU117 [GeForce GTX 1650] instead of GeForce GTX 1650
    - $<disk(/).used>       # Shows used space of the disk mounted at /
    - $<theme.gtk(3).name>  # Shows the GTK 3 theme name
    - $<gpu(1)>             # Shows the second GPU, as $<gpu> is number 0

    Use `--list-modules` to see all available modules and their submodules.

2. Command Tag ($())
    Runs a command through /bin/sh and outputs the result.
    Supports POSIX shell syntax including pipes and redirection, but not bash-only syntax.

    Syntax: $(command) or $(!command) (the output isn't counted in the line's width)

    Examples:
    - $(echo "hello")             # Outputs: hello
    - $(uname -r | cut -d'-' -f1) # Shows kernel version number only
    - $(!cbonsai -p)              # Draws a bonsai in an ASCII art file

3. Conditional Tag ($[])
    Displays different outputs based on conditions.

    Syntax: $[a,operator,b,then,else]
    Shows `then` if the comparison of a and b is true, `else` otherwise.

    Operators, written without spaces around them:
    - == and != compare as text, numbers too.
    - <, <=, > and >= compare plain numbers, as from $<ram.used(GiB)> and the `.raw` modules, not "2.81 GiB" or "17.69%"

    A module without a value, such as $<battery> without a battery, is empty text for == and !=.
    The other operators need a number, so they drop the whole line.

    Examples:
    - $[$<user.name>,==,toni,Welcome back!,Access denied]
    - $[$(date +%m-%d),==,12-25,Merry Christmas!,]
    - $[$<os.name.id>,==,arch,${green}I use arch btw,${red}Non-arch user]
    - $[$(date +%m-%d),==,12-25,Merry Christmas!,$<hide>]  # $<hide> drops the whole line
    - $[$<user.name>,!=,root,Hi $<user.name>,${red}You are root]
    - $[$<ram.used.perc.raw>,>=,80,${red}RAM is almost full,RAM is fine]
    - $[$<battery>,==,,No battery,$<battery>]

    Only the chosen branch is evaluated; the modules and commands in the other one don't run.

4. Color Tag (${})
    Applies colors and text formatting for following text.

    Basic syntax: ${color}, ${modifiers#RRGGBB} or ${modifiers:color}

    Color options:
    - Named colors from the config's [colors] table (cyan, purple, ...)
    - Hex colors: ${#ff00cc}
    - ANSI color escapes (SGR, ending with m): ${\\e[1;33m}, ${\\e[38;5;208m}
    - Special colors: ${auto} (uses logo colors)
    - Reset styles: ${0} (normal reset), ${1} (bold reset)

    Formatting modifiers (before the '#' of a hex color, or before a name and ':'):
    - ! = Bold
    - u = Underline
    - i = Italic
    - s = Strikethrough
    - l = Blink
    - b = Background color

    Examples:
        ${\\e[1;33m}Bold yellow
        ${u:red}Underlined red
        ${b#222222}${white}White on gray
        ${auto3}The 3rd logo color

    Notes:
    - with an image-logo, the ${auto} colors are the ones of the ascii-logo's art (by default the distro's).
    - The tag eats one backslash, so an ANSI escape is ${\\e[1;33m} with -m and in ASCII art files.
      In the config's layout, write "${\e[1;33m}" (TOML turns \e into the escape character) or '${\\e[1;33m}'.
      A [colors] value or --color isn't a tag, so "\e[1;33m" is enough there.

5. Percentage Tag ($%%)
    Calculates and displays colored percentages.

    Syntax: $%value,total% or $%!value,total% (inverted colors)

    Examples:
    - $%$<ram.used(MiB)>,$<ram.total(MiB)>%
    - $%$<swap.used>,$<ram.total>% (byte units, as in "512 MiB" and "15.50 GiB", can differ)
    - $%!50,100% (shows red if low)
    - $%$(cat /sys/class/power_supply/BAT0/capacity),100%

Escaping:
    A backslash makes the next character plain text: \$<os.name> prints $<os.name>,
    and \, inside $[] is a comma, not a separator. Write \\ for a backslash.

Pro Tip:
- Combine tags for powerful formatting:
  ${u#5522dd}$[$(date +%H),<,12,Good ${yellow}morning,Good ${#ff8800}afternoon]

FAQ:
Q: How can I use cbonsai as ASCII art?
A: 1. Create a text file containing: $(!cbonsai -p)
   2. Use: customfetch -s "/path/to/file.txt"
   3. Adjust offset for proper alignment (not dynamic)

Q: Does customfetch support nested tags?
A: Yes! Complex nesting is supported, for example:
   $<disk($<disk($[1,==,1,$(echo -n $<disk(/).mountdir>),23]).mountdir>)>
)");

// default customfetch config
inline constexpr std::string_view AUTOCONFIG = R"#([config]

# For more information on how customfetch works and the layout,
# Read either:
# * -w or --how-it-works
# * the manual customfetch.1
# * if on the android app, click the button "how it works" during widget configuration
layout = [
{}]

# The ASCII art near the layout:
# "os" for the OS ascii-art,
# a "/path/to/file" for your own,
# or "" for none.
# With an image-logo it isn't shown, but ${{auto}} takes its colors.
ascii-logo = {}

# An image to show instead of the ASCII art, or "" for none
image-logo = {}

# The program that draws image-logo: "kitty" or "viu".
# An image-logo needs one
image-backend = {}

# Path to where we'll take all the distros/OSs ascii arts.
# note: it MUST contain an "ascii" subdirectory.
# Left commented, it's the customfetch folder in $XDG_DATA_DIRS, here:
# data-dir = {}

# The variant of the distro's ASCII art to use ("small", "old", "retro").
# Basically will look for "<distro>_<variant>.txt" in data-dir.
# A distro without that variant shows its regular art.
# Leave it empty for regular.
ascii-logo-variant = {}

# Where the logo should be displayed.
# Values: "top" or "left" or "bottom"
logo-position = {}

# Offset between the ascii art and the layout
# Can also be a percentage of the terminal width the logo leaves, as a string like "20%"
offset = {}

# Padding between the start and the logo
logo-padding-left = {}

# Padding of the logo from the top
logo-padding-top = {}

# Padding of the layout from the top
layout-padding-top = {}

# Usually in neofetch/fastfetch, when your terminal size is too small,
# to render some text in 1 line, they don't wrap those lines, instead they truncate them.
# Enable/Disable if you want this
wrap-lines = {}

# Get the lines of the layout at the same time, so that slow modules and commands don't wait for each other.
# If false, each line waits for the one above it, for commands that must run in order
async = {}

# The byte unit of the modules that pick one, as in $<ram>:
# "iec" for KiB, MiB... (1KiB == 1024 bytes)
# "si" for kB, MB... (1kB == 1000 bytes)
byte-units = {}

# How many digits to show after the decimal point, from 0 to 10.
# This is for sizes, temperatures, frequencies and other numbers: 2 shows "6.39 GiB", and 1 shows "6.4 GiB".
# A size in a unit you choose, as in $<ram.used(GiB)>, always has 5.
decimals = {}

# The same for percentages: 2 shows "41.21%", and 0 shows "41%"
percentage-decimals = {}

# Colors to be used in percentage tag and modules.
# They are used as if you're using the color tag.
# It's an array just for "convenience"
# 1st color for good
# 2nd color for normal
# 3rd color for bad
percentage-colors = {}

# Paths of the pci.ids files to take the names of PCI devices from, such as GPUs.
# The first one that has the device is used, and if none does, the names built in customfetch
pci-ids-files = {}

# Color names for the color tag, as in ${{red}} or ${{u:purple}}.
# A value is anything the color tag takes: a hex color with its modifiers ("!#F08000"),
# an ANSI escape ("\e[1;31m"), or another name with optional modifiers ("magenta", "!u:cyan").
# The ANSI escapes follow your terminal's palette.
# --color name=value sets one from the command line.
[colors]
{}

# $<auto.disk> config
[auto.disk]
# Format for displaying the auto detected disks infos
# %1 = mount directory
# %2 = device path
# %3 = type of filesystem
# %4 = total amount of storage
# %5 = free amount of storage
# %6 = used amount of storage
# %7 = percentage of used storage
# %8 = percentage of free storage
fmt = {}

# Only print disks that matches the description
# of the following types:
# regular   = Regular disks (internal M.2 SSD, ...) (won't be specified)
# external  = External disks (USB, SATA, ...)
# read-only = Disks with read-only filesystems
# hidden    = Disks that are not really mounted by the user
display-types = {}

# In some OSes such as NixOS or Android, there might be some directories that are bind mounted.
# Bind mounted directories create an additional view of an existing directory,
# and `statfs()` on the mount point will return the filesystem statistics of the original directory.
# Set it to true to show them too.
show-duplicated = {}

# $<os.uptime> config
[os.uptime]
# What follows the number of each unit, singular then plural.
# e.g: hours = ["hr", "hrs"] -> "Uptime: 1hr" or "Uptime: 3hrs"
# A unit that is 0 is left out.
days  = {}
hours = {}
mins  = {}
secs  = {}

# What goes between the units
separator = {}

# $<os.pkgs> config
[os.pkgs]
# Ordered list of which packages installed count should be displayed in $<os.pkgs>
# remember to not enter the same name twice, else the world will finish
# Choices: pacman, dpkg, flatpak, apk
#
# Pro-tip: if your package manager isn't listed here, yet,
# use the command tag in the layout
# e.g "Packages: $(pacman -Q | wc -l) (pacman)"
pkg-managers = {}

# Distros and package manager specific
# package manager paths for getting the packages count from path.
# They are arrays so you can add multiple paths.
#
# If you don't know what these are, leave them by default settings
pacman-dirs  = {}
dpkg-files   = {}
flatpak-dirs = {}
apk-files    = {}

# $<gpu> config
[gpu]
# Paths of the amdgpu.ids files, which have more exact names for AMD GPUs.
# They're used before pci-ids-files
amdgpu-ids-files = {}
)#";

// The cufetchpm.toml template of `cufetchpm gen-manifest`
inline constexpr std::string_view AUTO_MANIFEST = R"([repository]
# The repositry name.
# It must contain only alpha-numeric characters and symbols such as '-' or '_'
name = "repo_name"

# The repository git clone / homepage url.
url = "https://github.com/user/repo"

# Platform-dependent packages required to build all plugins in this repository.
# NOTE: This will ONLY tell the user which packages are missing;
#       it will not actually install them.
#
# Use the "all" key for dependencies common to every platform.
# Current platforms: all, linux, macos, android
[dependencies]
all     = ["pkg-config", "cmake"]
linux   = ["wayland-protocols", "xorg-dev"]
android = ["ndk-build"]
macos   = ["gtk+3"]

# From now on, each table that is neiter "repository" nor "dependencies" will be treated as a plugin entry.
# The tables' names still must conform alpha-numeric characters and symbols such as '-' or '_'
[test-plugin]

# The plugin description.
description = "Test plugin"

# The plugin authors.
authors = ["user1", "friend_user1"]

# The plugin SPDX License Identifiers (not validated)
licenses = ["MIT", "GPL-2.0"]

# A list of registered root modules the plugin can provide.
prefixes = ["github", "git"]

# What platforms are supported by the plugin (case-sensitive).
# Use just ["all"] for cross-platform plugins.
# Current platforms: all, linux, macos, android
platforms = ["all"]

# The directory where the final plugin output shall be seen.
# It will be evaluated/checked after building the plugin library.
# The path is relative to the repository root unless absolute.
output-dir = "build/plugin-dir/"

# A list of commands to be executed for building the plugin.
# All commands are executed in a single shared shell session,
# so environment variables, `cd`, and other shell state persist across steps.
# Commands are executed in order and stop at the first failure.
build-steps = [
    "make -C ./test-plugin-entry/",
    "mkdir -p ./build/plugin-dir/",
    "mv ./test-plugin-entry/library.so ./build/plugin-dir/library.so"
])";

#endif  // _TEXTS_HPP_
