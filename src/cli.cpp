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

#include "cli.hpp"

#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "config.hpp"
#include "die.hpp"
#include "fmt/compile.h"
#include "fmt/format.h"
#include "fmt/ranges.h"
#include "getopt_port.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "switch_fnv1a.hpp"
#include "texts.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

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

// Print the version and some other infos, then exit successfully
static void version()
{
    const std::string& version = fmt::format(
        "customfetch {} built from branch '{}' at {} commit '{}' ({}).\n"
        "Date: {}\n"
        "Tag: {}",
        VERSION,
        GIT_BRANCH,
        GIT_DIRTY,
        GIT_COMMIT_HASH,
        GIT_COMMIT_MESSAGE,
        GIT_COMMIT_DATE,
        GIT_TAG);

    fmt::print("{}", version);
    fmt::print("\n");

    // if only everyone would not return error when querying the program version :(
    std::exit(EXIT_SUCCESS);
}

// Print the args help menu, then exit successfully
static void help()
{
    fmt::print(FMT_COMPILE("{}"), customfetch_help);
    fmt::print("\n");
    std::exit(EXIT_SUCCESS);
}

// Print how customfetch works, then exit successfully
static void explain_how_this_works()
{
    fmt::print(FMT_COMPILE("{}"), explain_customfetch);
    fmt::print("\n");
    std::exit(EXIT_SUCCESS);
}

void list_logos(const std::string& data_dir)
{
    debug("data-dir = {}", data_dir);
    std::error_code              ec;
    const fs::directory_iterator logos{ data_dir, ec };
    if (ec)
        die("can't read the logos in '{}': {}", data_dir, ec.message());

    std::vector<std::string> list;
    for (const auto& logo : logos)
    {
        if (logo.is_regular_file())
            list.push_back(logo.path().stem());
    }

    std::ranges::sort(list);

    fmt::print("{}", fmt::join(list, "\n"));
    fmt::print("\n");
}

void modules_list()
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
        "(auto) chooses the unit; pass one as an argument to pick it instead: {0}$<ram.used(GiB)>{1}\n"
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

static constexpr const char *optstring = "VhwnLlNa:o:C:O:i:I:d:D:p:s:m:";
static const struct option opts[] = {
    {"version",          no_argument,       0, 'V'},
    {"help",             no_argument,       0, 'h'},
    {"list-modules",     no_argument,       0, 'l'},
    {"how-it-works",     no_argument,       0, 'w'},
    {"logo-only",        no_argument,       0, 'L'},
    {"no-logo",          no_argument,       0, 'n'},
    {"no-color",         no_argument,       0, 'N'},
    {"ascii-logo-variant", required_argument, 0, 'a'},
    {"offset",           required_argument, 0, 'o'},
    {"override",         required_argument, 0, 'O'},
    {"config",           required_argument, 0, 'C'},
    {"layout-line",      required_argument, 0, 'm'},
    {"logo-position",    required_argument, 0, 'p'},
    {"data-dir",         required_argument, 0, 'D'},
    {"distro",           required_argument, 0, 'd'},
    {"ascii-logo",       required_argument, 0, 's'},
    {"image-logo",       required_argument, 0, 'I'},
    {"image-backend",    required_argument, 0, 'i'},

    {"list-logos",           no_argument,       0, long_opt("list-logos")},
    {"no-commands",          no_argument,       0, long_opt("no-commands")},
    {"debug",                optional_argument, 0, long_opt("debug")},
    {"gen-config",           optional_argument, 0, long_opt("gen-config")},
    {"live-mode",            optional_argument, 0, long_opt("live-mode")},
    {"color",                required_argument, 0, long_opt("color")},

    {0,0,0,0}
};

fs::path parse_config_path(int argc, char* argv[], const fs::path &config_dir)
{
    int opt = 0;
    int option_index = 0;
    fs::path config = config_dir / "config.toml";
    opterr = 0;

    while ((opt = getopt_long(argc, argv, optstring, opts, &option_index)) != -1)
    {
        switch (opt)
        {
            // getopt_long() stops at the first argument that isn't an option, so skip their values
            case long_opt("debug"):
            case long_opt("gen-config"):
            case long_opt("live-mode"):
                (void)OPTIONAL_ARGUMENT_IS_PRESENT;
                break;

            case 'C':
                config = expand_var(optarg); break;
        }
    }

    return config;
}

bool parseargs(int argc, char* argv[])
{
    int opt = 0;
    int option_index = 0;
    opterr = 1; // re-enable since before we disabled for "invalid option" error

    /* parse operation */
    optind = 1;
    while ((opt = getopt_long(argc, argv, optstring, opts, &option_index)) != -1)
    {
        switch (opt)
        {
            case 0:
                break;
            case '?':
            case ':':
            {
                // With a missing argument optind is past the end of argv
                const std::string& name = optopt != 0 ? fmt::format("-{}", static_cast<char>(optopt))
                                                      : std::string(argv[std::min(optind, argc) - 1]);
                if (optind > argc)
                    die("option '{}' needs an argument. See --help", name);
                die("invalid option '{}'. See --help", name);
            }

            case 'V':
                version(); break;
            case 'h':
                help(); break;
            case 'l':
                g_config->args_list_modules = true; break;
            case 'w':
                explain_how_this_works(); break;
            case long_opt("list-logos"):
                g_config->args_list_logos = true; break;
            case 'o':
                g_config->OverrideOption("config.offset", optarg); break;
            case 'C': // we have already did it in parse_config_path()
                break;
            case 'D':
                g_config->OverrideOption("config.data-dir", optarg); break;
            case 'd':
                g_config->args_custom_distro = str_tolower(optarg);
                g_config->OverrideOption("config.ascii-logo", "os");
                break;
            case 'm':
                g_config->args_layout.push_back(optarg); break;
            case 'p':
                g_config->OverrideOption("config.logo-position", optarg); break;
            case 's':
                g_config->OverrideOption("config.ascii-logo", optarg);
                g_config->OverrideOption("config.image-logo", "");
                break;
            case 'I':
                g_config->OverrideOption("config.image-logo", optarg); break;
            case 'i':
                g_config->OverrideOption("config.image-backend", optarg); break;
            case 'O':
                MUST_OK(g_config->OverrideOption(optarg), die("{}", _r.error_v())); break;
            case 'N':
                g_config->args_disable_colors = true; break;
            case 'a':
                g_config->OverrideOption("config.ascii-logo-variant", optarg); break;
            case 'n':
                g_config->OverrideOption("config.ascii-logo", "");
                g_config->OverrideOption("config.image-logo", "");
                break;
            case 'L':
                g_config->args_print_logo_only = true; break;

            case long_opt("no-commands"):
                g_config->args_disallow_commands = true; break;

            case long_opt("live-mode"):
                if (!OPTIONAL_ARGUMENT_IS_PRESENT)
                    g_config->live_mode_ms = 1000;
                else if (const std::optional<std::uint32_t> ms = str_to_num<std::uint32_t>(optarg))
                    g_config->live_mode_ms = *ms;
                else
                    die("--live-mode takes a whole number from 0 to {}, not '{}'", std::numeric_limits<std::uint32_t>::max(), optarg);
                break;

            case long_opt("color"):
            {
                const std::string_view arg = optarg;
                const size_t           pos = arg.find('=');
                if (pos == arg.npos)
                    die("color '{}' has no '=' between its name and value. See --help", arg);
                g_config->OverrideOption(fmt::format("colors.{}", arg.substr(0, pos)), std::string(arg.substr(pos + 1)));
                break;
            }

            case long_opt("debug"):
                if (OPTIONAL_ARGUMENT_IS_PRESENT)
                    g_debug_print = bool_arg("debug", optarg);
                else
                    g_debug_print = true;
                break;

            case long_opt("gen-config"):
            {
                const fs::path path = OPTIONAL_ARGUMENT_IS_PRESENT ? fs::path(expand_var(optarg)) : g_config->GetConfigPath();
                const Result<bool>& written = g_config->GenerateConfig(path);
                MUST_OK(written, die("{}", _r.error_v()));
                std::exit(written.get() ? EXIT_SUCCESS : EXIT_FAILURE);
            }

            default:
                return false;
        }
    }

    // getopt_long() stops at the first argument that isn't an option, and the ones after it would be ignored
    if (optind < argc)
        die("unexpected argument '{}'. See --help", argv[optind]);

    return true;
}

// clang-format on
// NOLINTEND
