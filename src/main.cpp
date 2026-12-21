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

#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <ranges>
#include <string>
#include <thread>
#include <vector>

#include "config.hpp"
#include "core_modules.hh"
#include "die.hpp"
#include "display.hpp"
#include "dylib.hpp"
#include "fmt/base.h"
#include "fmt/compile.h"
#include "fmt/ranges.h"
#include "getopt_port.h"
#include "platform.hpp"
#include "switch_fnv1a.hpp"
#include "texts.hpp"
#include "util.hpp"
#include "util/paths.hpp"
#include "util/strings.hpp"
#include "util/term.hpp"

#if (!__has_include("version.h"))
#  error "version.h not found, please generate it with ./scripts/generateVersion.sh"
#else
#  include "version.h"
#endif

// clang-format off
// https://cfengine.com/blog/2021/optional-arguments-with-getopt-long/
// because "--opt-arg arg" won't work
// but "--opt-arg=arg" will
#define OPTIONAL_ARGUMENT_IS_PRESENT \
    ((optarg == nullptr && optind < argc && argv[optind][0] != '-') \
     ? (bool) (optarg = argv[optind++]) \
     : (optarg != nullptr))
// clang-format on

using namespace std::string_view_literals;

bool g_display_modules    = false;
bool g_display_list_logos = false;

// Print the version and some other infos, then exit successfully
static void version()
{
    std::string version{ fmt::format(
        "customfetch {} built from branch '{}' at {} commit '{}' ({}).\n"
        "Date: {}\n"
        "Tag: {}",
        VERSION,
        GIT_BRANCH,
        GIT_DIRTY,
        GIT_COMMIT_HASH,
        GIT_COMMIT_MESSAGE,
        GIT_COMMIT_DATE,
        GIT_TAG) };

#if !(USE_DCONF)
    version += "\n\nNO flags were set\n";
#else
    version += "\n\nset flags:\n";
#  if USE_DCONF
    version += "USE_DCONF\n";
#  endif
#endif

    fmt::print("{}", version);
    fmt::print("\n");

    // if only everyone would not return error when querying the program version :(
    std::exit(EXIT_SUCCESS);
}

// Print the args help menu, then exit with code depending if it's from invalid or -h arg
static void help(bool invalid_opt = false)
{
    fmt::print(FMT_COMPILE("{}"), customfetch_help);
    fmt::print("\n");
    std::exit(invalid_opt);
}

// Print how customfetch works, then exit successfully
static void explain_how_this_works()
{
    fmt::print(FMT_COMPILE("{}"), explain_customfetch);
    fmt::print("\n");
    std::exit(EXIT_SUCCESS);
}

// Print the names of the ASCII logos in a folder, which -d takes
// @param data_dir The folder, usually data-dir/ascii
static void list_logos(const std::string& data_dir)
{
    debug("data-dir = {}", data_dir);
    if (access(data_dir.c_str(), F_OK) != 0)
        die("failed to access data directory '{}'", data_dir);

    std::vector<std::string> list;
    for (const auto& logo : fs::directory_iterator{ data_dir })
    {
        if (logo.is_regular_file())
            list.push_back(logo.path().stem());
    }

    std::ranges::sort(list);

    fmt::print("{}", fmt::join(list, "\n"));
    fmt::print("\n");
}

// Print all modules you can put in $<> as a tree, then exit successfully
static void modules_list()
{
    struct node_t
    {
        std::string_view    name;
        const module_t*     module = nullptr;
        std::vector<size_t> children;
    };

    // Built from the dotted names, so a plugin's "os.foo" still lands under "os" whatever the registration order.
    // nodes[0] is a nameless root
    std::vector<node_t> nodes(1);
    // The tree glyphs are 3 columns wide per level below the roots
    size_t name_width = 0;
    for (const module_t& module : cf_get_modules())
    {
        size_t node = 0, depth = 0;
        for (size_t start = 0; start <= module.name.size(); ++depth)
        {
            size_t end = module.name.find('.', start);
            if (end == std::string::npos)
                end = module.name.size();
            const std::string_view part = std::string_view(module.name).substr(start, end - start);
            start                       = end + 1;
            name_width                  = std::max(name_width, depth * 3 + part.length());

            const auto it = std::find_if(nodes[node].children.begin(),
                                         nodes[node].children.end(),
                                         [&](const size_t child) { return nodes[child].name == part; });
            if (it != nodes[node].children.end())
            {
                node = *it;
                continue;
            }
            nodes[node].children.push_back(nodes.size());
            node = nodes.size();
            nodes.push_back({ .name = part, .module = nullptr, .children = {} });
        }
        // The first registered wins, as in the parser
        if (!nodes[node].module)
            nodes[node].module = &module;
    }

    const bool        color  = isatty(STDOUT_FILENO) && !g_config->args_disable_colors;
    const char* const bold   = color ? "\033[1m" : "";
    const char* const dim    = color ? "\033[2m" : "";
    const char* const blue   = color ? "\033[1;34m" : "";
    const char* const yellow = color ? "\033[33m" : "";
    const char* const reset  = color ? "\033[0m" : "";

    fmt::print(
        "Modules for the layout and the ASCII art. Join the names with dots: {0}$<cpu.freq.max>{1}\n"
        "Some take an argument in parentheses, and some need one: {0}$<disk(/).used>{1}, {0}$<theme.gtk(3).name>{1}\n"
        "(auto) chooses the unit; pass one as an argument to get a plain number instead: {0}$<ram.used(GiB)>{1}\n"
        "{2}(group){1} marks a block that has no value of its own. Use one of its submodules\n",
        bold,
        reset,
        yellow);

    struct entry_t
    {
        size_t node, depth;
        bool   last;
    };
    std::vector<entry_t> stack;
    // last_at[d] is whether the ancestor at depth d was the last of its siblings, for the "|" continuation lines
    std::vector<bool> last_at;
    for (const size_t child : std::views::reverse(nodes[0].children))
        stack.push_back({ .node = child, .depth = 0, .last = false });
    while (!stack.empty())
    {
        const entry_t entry = stack.back();
        stack.pop_back();
        const node_t& node = nodes[entry.node];

        std::string prefix;
        if (entry.depth == 0)
        {
            fmt::print("\n");
        }
        else
        {
            for (size_t d = 1; d < entry.depth; ++d)
                prefix += last_at[d] ? "   " : "│  ";
            prefix += entry.last ? "└─ " : "├─ ";
        }
        last_at.resize(entry.depth + 1);
        last_at[entry.depth] = entry.last;

        const bool        is_group   = !node.module || !node.module->handler;
        const char* const name_style = is_group ? blue : (entry.depth == 0 ? bold : "");
        fmt::print("{}{}{}{}{}{}", dim, prefix, reset, name_style, node.name, reset);

        const std::string_view desc    = node.module ? std::string_view(node.module->description) : "";
        const std::string_view example = node.module ? std::string_view(node.module->example) : "";
        fmt::print("{:<{}}  {}", "", name_width - entry.depth * 3 - node.name.length(), desc);
        if (!example.empty())
            fmt::print(" {}[{}]{}", dim, example, reset);
        if (is_group)
            fmt::print("{}{}(group){}", desc.empty() && example.empty() ? "" : " ", yellow, reset);
        fmt::print("\n");

        const std::vector<size_t>& children = node.children;
        for (auto it = children.rbegin(); it != children.rend(); ++it)
            stack.push_back({ .node = *it, .depth = entry.depth + 1, .last = it == children.rbegin() });
    }
}

// The whole number a numeric option takes, else exit with an error
template <typename T>
static T number_arg(const char* name, const char* arg)
{
    const std::optional<T> value = str_to_num<T>(arg);
    if (!value)
        die("--{} takes a whole number from 0 to {}, not '{}'", name, std::numeric_limits<T>::max(), arg);
    return *value;
}

// clang-format off
// NOLINTBEGIN
// The value of a [<BOOL>] option, else exit with an error
static bool bool_arg(const char* name, const std::string_view arg)
{
    if (arg.empty() || arg == "true" || arg == "1" || arg == "enable")
        return true;
    if (arg == "false" || arg == "0" || arg == "disable")
        return false;
    die("--{} takes true, 1, enable, false, 0 or disable, not '{}'", name, arg);
}

// parseargs() but only for parsing the user config path trough args
// and so we know where the config is before parseargs()
static fs::path parse_config_path(int argc, char* argv[], const fs::path &config_dir)
{
    int opt = 0;
    int option_index = 0;
    opterr = 0;
    const char *optstring = "-C:";
    static const struct option opts[] = {
        {"config", required_argument, 0, 'C'},
        {0,0,0,0}
    };

    while ((opt = getopt_long(argc, argv, optstring, opts, &option_index)) != -1)
    {
        switch (opt)
        {
            // skip errors or anything else
            case 0:
            case '?':
                break;

            case 'C':
                if (!fs::exists(optarg))
                    die("config file '{}' doesn't exist", optarg);
                return optarg;
        }
    }

    return config_dir / "config.toml";
}

/**
 * Hashes a long-only option name into its getopt_long() `val`.
 * Fails to compile if the hash is one of the values getopt_long() returns itself (-1, 0, 1, ':', '?', short options)
 **/
static consteval int long_opt(const char* name)
{
    const uint32_t hash = fnv1a32::hash(name);
    if (hash <= 0xFF || hash == UINT32_MAX)
        throw "long option hash collides with a getopt_long() return value";
    return static_cast<int>(hash);
}

static bool parseargs(int argc, char* argv[])
{
    int opt = 0;
    int option_index = 0;
    opterr = 1; // re-enable since before we disabled for "invalid option" error
    const char *optstring = "-VhwnLlNa:o:C:O:i:d:D:p:s:m:";
    static const struct option opts[] = {
        {"version",          no_argument,       0, 'V'},
        {"help",             no_argument,       0, 'h'},
        {"list-modules",     no_argument,       0, 'l'},
        {"how-it-works",     no_argument,       0, 'w'},
        {"logo-only",        no_argument,       0, 'L'},
        {"no-logo",          no_argument,       0, 'n'},
        {"no-color",         no_argument,       0, 'N'},
        {"ascii-logo-type",  required_argument, 0, 'a'},
        {"offset",           required_argument, 0, 'o'},
        {"override",         required_argument, 0, 'O'},
        {"config",           required_argument, 0, 'C'},
        {"layout-line",      required_argument, 0, 'm'},
        {"logo-position",    required_argument, 0, 'p'},
        {"data-dir",         required_argument, 0, 'D'},
        {"distro",           required_argument, 0, 'd'},
        {"source-path",      required_argument, 0, 's'},
        {"image-backend",    required_argument, 0, 'i'},

        {"list-logos",           no_argument,       0, long_opt("list-logos")},
        {"disallow-command-tag", no_argument,       0, long_opt("disallow-command-tag")},
        {"sep-reset-after",      optional_argument, 0, long_opt("sep-reset-after")},
        {"debug",                optional_argument, 0, long_opt("debug")},
        {"wrap-lines",           optional_argument, 0, long_opt("wrap-lines")},
        {"gen-config",           optional_argument, 0, long_opt("gen-config")},
        {"sep-reset",            required_argument, 0, long_opt("sep-reset")},
        {"title-sep",            required_argument, 0, long_opt("title-sep")},
        {"logo-padding-top",     required_argument, 0, long_opt("logo-padding-top")},
        {"logo-padding-left",    required_argument, 0, long_opt("logo-padding-left")},
        {"layout-padding-top",   required_argument, 0, long_opt("layout-padding-top")},
        {"loop-ms",              required_argument, 0, long_opt("loop-ms")},
        {"color",                required_argument, 0, long_opt("color")},

        {0,0,0,0}
    };

    /* parse operation */
    optind = 1;
    while ((opt = getopt_long(argc, argv, optstring, opts, &option_index)) != -1)
    {
        switch (opt)
        {
            case 0:
                break;
            case '?':
                help(EXIT_FAILURE); break;

            case 'V':
                version(); break;
            case 'h':
                help(); break;
            case 'l':
                g_display_modules = true; break;
            case 'w':
                explain_how_this_works(); break;
            case long_opt("list-logos"):
                g_display_list_logos = true; break;
            case 'o':
                g_config->OverrideOption("config.offset", optarg); break;
            case 'C': // we have already did it in parse_config_path()
                break;
            case 'D':
                g_config->OverrideOption("config.data-dir", optarg); break;
            case 'd':
                g_config->args_custom_distro = str_tolower(optarg); break;
            case 'm':
                g_config->args_layout.push_back(optarg); break;
            case 'p':
                g_config->OverrideOption("config.logo-position", optarg); break;
            case 's':
                g_config->OverrideOption("config.source-path", optarg); break;
            case 'i':
                if (std::strcmp(optarg, "kitty") == 0)
                    g_config->args_image_backend = ImageBackend::Kitty;
                else if (std::strcmp(optarg, "viu") == 0)
                    g_config->args_image_backend = ImageBackend::Viu;
                else
                    die("--image-backend takes kitty or viu, not '{}'", optarg);
                break;
            case 'O':
                MUST_OK(g_config->OverrideOption(optarg), die("{}", _r.error_v())); break;
            case 'N':
                g_config->args_disable_colors = true; break;
            case 'a':
                g_config->OverrideOption("config.ascii-logo-type", optarg); break;
            case 'n':
                g_config->args_disable_source = true; break;
            case 'L':
                g_config->args_print_logo_only = true; break;

            case long_opt("disallow-command-tag"):
                g_config->args_disallow_commands = true; break;

            case long_opt("logo-padding-top"):
                g_config->OverrideOption("config.logo-padding-top", number_arg<std::uint16_t>("logo-padding-top", optarg)); break;

            case long_opt("logo-padding-left"):
                g_config->OverrideOption("config.logo-padding-left", number_arg<std::uint16_t>("logo-padding-left", optarg)); break;

            case long_opt("layout-padding-top"):
                g_config->OverrideOption("config.layout-padding-top", number_arg<std::uint16_t>("layout-padding-top", optarg)); break;

            case long_opt("loop-ms"):
                g_config->loop_ms = number_arg<std::uint32_t>("loop-ms", optarg); break;

            case long_opt("color"):
            {
                const std::string_view arg = optarg;
                const size_t           pos = arg.find('=');
                if (pos == arg.npos)
                    die("color '{}' has no '=' between its name and value. See --help", arg);
                g_config->OverrideOption(fmt::format("colors.{}", arg.substr(0, pos)), std::string(arg.substr(pos + 1)));
                break;
            }

            case long_opt("sep-reset"):
                g_config->OverrideOption("config.sep-reset", optarg); break;

            case long_opt("title-sep"):
                g_config->OverrideOption("config.title-sep", optarg); break;

            case long_opt("wrap-lines"):
                if (OPTIONAL_ARGUMENT_IS_PRESENT)
                    g_config->OverrideOption("config.wrap-lines", bool_arg("wrap-lines", optarg));
                else
                    g_config->OverrideOption("config.wrap-lines", true);
                break;

            case long_opt("debug"):
                if (OPTIONAL_ARGUMENT_IS_PRESENT)
                    g_debug_print = bool_arg("debug", optarg);
                else
                    g_debug_print = true;
                break;

            case long_opt("gen-config"):
                std::exit(g_config->GenerateConfig(OPTIONAL_ARGUMENT_IS_PRESENT ? optarg : g_config->GetConfigPath())
                              ? EXIT_SUCCESS
                              : EXIT_FAILURE);

            case long_opt("sep-reset-after"):
                if (OPTIONAL_ARGUMENT_IS_PRESENT)
                    g_config->OverrideOption("config.sep-reset-after", bool_arg("sep-reset-after", optarg));
                else
                    g_config->OverrideOption("config.sep-reset-after", true);
                break;

            default:
                return false;
        }
    }

    return true;
}

// clang-format on
// NOLINTEND
int main(int argc, char* argv[])
{
    const Result<fs::path>& config_dir = get_config_dir();
    MUST_OK(config_dir, die("{}", _r.error_v()));

    g_config = std::make_unique<Config>(parse_config_path(argc, argv, config_dir.get()), config_dir.get());
    if (!parseargs(argc, argv))
        return 1;
    MUST_OK(g_config->LoadConfigFile(g_config->GetConfigPath()), die("{}", _r.error_v()));
    if (!g_config->args_custom_distro.empty() && !g_config->args_disable_source &&
        !fs::exists(display::detect_distro()))
        die("there's no logo for the distro '{}' in {}/ascii, see --list-logos",
            g_config->args_custom_distro,
            g_config->data_dir);

    std::vector<dylib::library> plugins;
    const fs::path              plugin_dir = g_config->GetConfigDirPath() / "plugins";
    fs::create_directories(plugin_dir);
    for (const auto& entry : fs::recursive_directory_iterator{ plugin_dir })
    {
        if (!entry.is_regular_file() || entry.path().extension() != dylib::decorations::os_default().suffix)
            continue;

        debug("loading plugin at {}!", entry.path().string());

        try
        {
            dylib::library plugin(fs::absolute(entry.path()));
            plugin.get_function<void(void*, const TomlAPI&)>("start")(plugin.native_handle(), *g_config);
            plugins.push_back(std::move(plugin));
        }
        catch (const dylib::exception& e)
        {
            warn("Failed to load plugin at '{}': {}", entry.path().string(), e.what());
        }
    }

    // The "conflicting" modules won't be overwritten by the main ones.
    // First the external modules, then the core ones.
    MUST_OK(core_plugins_start(), die("{}", _r.error_v()));

    if (g_display_modules)
    {
        modules_list();
        return 0;
    }
    else if (g_display_list_logos)
    {
        list_logos(g_config->data_dir + "/ascii");
        return 0;
    }

    const std::vector<module_t>& modules = cf_get_modules();
    module_map_t                 module_map;

    debug("modules count: {}", modules.size());
    for (const module_t& module : modules)
    {
        debug("adding module {} (has handler: {})", module.name, module.handler != nullptr);
        if (!module.handler)
            continue;

        module_map.emplace(module.name, module);
    }

    g_is_live_mode = (g_config->loop_ms >= 200);

    std::string path = g_config->display_distro ? display::detect_distro() : g_config->source_path;

    if (!g_config->ascii_logo_type.empty() && g_config->display_distro)
    {
        std::string  logo_type_path{ path };
        const size_t pos = path.rfind('.');

        if (pos != std::string::npos)
            logo_type_path.insert(pos, "_" + g_config->ascii_logo_type);
        else
            logo_type_path += "_" + g_config->ascii_logo_type;

        if (fs::exists(logo_type_path))
            path = logo_type_path;
    }

    debug("{} path = {}", __PRETTY_FUNCTION__, path);

    if (!fs::exists(path) && !g_config->args_disable_source)
    {
        path                     = fs::temp_directory_path() / "customfetch_ascii_logo-XXXXXX";
        display::g_ascii_logo_fd = mkstemp(path.data());
        if (display::g_ascii_logo_fd < 0)
            die("Failed to create temp path at {}: {}", path, strerror(errno));
        write(display::g_ascii_logo_fd, ascii_logo.data(), ascii_logo.size());
    }

    if (!g_config->wrap_lines)
    {
        // https://en.cppreference.com/w/c/program/exit
        std::atexit(enable_cursor);

        // hide cursor and disable line wrapping
        fmt::print("\x1B[?25l\x1B[?7l");
    }

    const Result<display::source_t> source = display::load(path, module_map);
    MUST_OK(source, die("{}", _r.error_v()));

    render_context_t ctx{ .modules     = module_map,
                          .no_colors   = g_config->args_disable_colors,
                          .no_commands = g_config->args_disallow_commands };

    if (g_is_live_mode)
    {
        enable_raw_mode();
        const std::chrono::milliseconds sleep_ms{ g_config->loop_ms };

        while (true)
        {
            if (kbhit())
            {
                char c;
                read(STDIN_FILENO, &c, 1);
                if (c == 'q' || c == 'Q')
                {
                    info("exiting...\n");
                    disable_raw_mode();
                    break;
                }
            }

            // clear screen and go to position 0, 0
            write(STDOUT_FILENO, "\33[H\33[2J", 7);
            fmt::print("\033[0;0H");

            const Result<std::vector<std::string>>& rendered = display::render(source.get(), ctx);
            MUST_OK(rendered, die("{}", _r.error_v()));
            display::print(rendered.get());
            std::this_thread::sleep_for(sleep_ms);
        }
    }
    else
    {
        const Result<std::vector<std::string>>& rendered = display::render(source.get(), ctx);
        MUST_OK(rendered, die("{}", _r.error_v()));
        display::print(rendered.get());
    }

    // enable both of them again
    if (!g_config->wrap_lines)
        enable_cursor();

    core_plugins_finish();
    for (const dylib::library& plugin : plugins)
    {
        try
        {
            plugin.get_function<void(void*)>("finish")(plugin.native_handle());
        }
        catch (const dylib::exception& e)
        {
            debug("{}", e.what());
        }
    }
    plugins.clear();

    return 0;
}
