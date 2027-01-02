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

// Implementation of the system behind displaying/rendering the information

#include "display.hpp"

#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "config.hpp"
#include "core_modules.hh"
#include "fmt/format.h"
#include "fmt/ranges.h"
#include "libcufetch/common.hh"
#include "parse.hpp"
#include "platform.hpp"
#include "stb_image.h"
#include "util/paths.hpp"
#include "util/strings.hpp"
#include "util/term.hpp"

// The path of a distro's ASCII art in data-dir, its ascii-logo-variant one if it has that
static std::string distro_art(const std::string_view name)
{
    std::string path = fmt::format("{}/ascii/{}.txt", g_config->data_dir, name);
    if (!g_config->ascii_logo_variant.empty())
    {
        const std::string variant =
            fmt::format("{}/ascii/{}_{}.txt", g_config->data_dir, name, g_config->ascii_logo_variant);
        std::error_code ec;
        if (fs::exists(variant, ec))
            return variant;
        debug("ascii-logo-variant: '{}' doesn't exist", variant);
    }
    return path;
}

std::string display::detect_distro()
{
    if (!g_config->args_custom_distro.empty())
        return distro_art(g_config->args_custom_distro);

    // Without it, fs::exists() throws on a data-dir we can't access
    std::error_code ec;
    if (const Result<std::string>& id = os_name_id(nullptr); id.ok())
    {
        const std::string path = distro_art(str_tolower(id.get()));
        debug("looking for the distro's logo, by ID: '{}'", path);
        if (fs::exists(path, ec))
            return path;
    }

    if (const Result<std::string>& name = os_name(nullptr); name.ok())
    {
        const std::string path = distro_art(str_tolower(name.get()));
        debug("looking for the distro's logo, by name: '{}'", path);
        if (fs::exists(path, ec))
            return path;
    }

#if CF_ANDROID
    return distro_art("android");
#elif CF_MACOS
    return distro_art("mac");
#else
    return distro_art("linux");
#endif
}

// Evaluate a line, and parse it if it's the first time. An error tells which line it is
static Result<line_t> eval_line(display::source_line_t& line,
                                const LineKind          kind,
                                const size_t            number,
                                render_context_t&       ctx)
{
    if (!line.parsed)
        line.parsed = ParsedString::Parse(line.text, kind, ctx.modules);

    Result<line_t> res = line.parsed->ok() ? line.parsed->get().Eval(ctx) : Err(line.parsed->error_v());
    if (!res.ok())
        return Err("{} line {}, at {}", kind == LineKind::Logo ? "logo" : "layout", number, res.error_v());
    return res;
}

// Evaluate the layout's lines. A module that failed drops its line, one that added lines replaces it with them
static std::vector<std::string> eval_layout(std::vector<display::source_line_t>& lines,
                                            render_context_t&                    ctx,
                                            std::vector<std::string>&            errors)
{
    std::vector<Result<line_t>> results(lines.size(), Ok(line_t{}));

    // Each thread starts another one while there are lines left, so there are only as many as the slow lines need
    std::atomic<size_t>         next = 0;
    const std::function<void()> work = [&] {
        std::future<void> other;
        if (g_config->async && next + 1 < lines.size())
            other = std::async(work);
        for (size_t i; (i = next.fetch_add(1, std::memory_order_relaxed)) < lines.size();)
        {
            const auto start                                     = std::chrono::steady_clock::now();
            results[i]                                           = eval_line(lines[i], LineKind::Layout, i + 1, ctx);
            const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
            debug("layout line {} took {:.2f} ms{}: '{}'",
                  i + 1,
                  time.count(),
                  results[i].ok() && results[i].get().hidden ? " and is hidden, as a module failed" : "",
                  lines[i].text);
        }
        if (other.valid())
            other.get();
    };
    work();

    std::vector<std::string> layout(g_config->layout_padding_top);
    layout.reserve(layout.size() + lines.size());

    for (Result<line_t>& res : results)
    {
        if (!res.ok())
        {
            errors.push_back(std::move(res.error_v()));
            continue;
        }
        line_t& line = res.get();
        if (line.hidden)
            continue;

        if (!line.extra_lines.empty())
        {
            layout.insert(layout.end(),
                          std::make_move_iterator(line.extra_lines.begin()),
                          std::make_move_iterator(line.extra_lines.end()));
            continue;
        }

        if (!ctx.no_colors)
            line.text.insert(0, NOCOLOR);
        layout.push_back(std::move(line.text));
    }

    return layout;
}

// Clear the screen and draw the image with its backend, which scales it to `width` columns and `height` rows
static Result<> draw_image(const fs::path& path, const size_t width, const size_t height)
{
    const size_t left = g_config->logo_padding_left;
    const size_t top  = g_config->logo_padding_top;

    // An image logo at the bottom is drawn as on the left
    std::vector<std::string> cmd;
    if (g_config->image_backend == ImageBackend::Kitty)
        cmd = { "kitty",
                "+kitten",
                "icat",
                "--align",
                g_config->logo_position == LogoPosition::Top ? "center" : "left",
                "--place",
                fmt::format("{}x{}@{}x{}", width, height, left, top),
                path.string() };
    else
        cmd = { "viu", "-t", "-w", fmt::to_string(width), "-h", fmt::to_string(height), path.string() };

    std::vector<char*> argv;
    argv.reserve(cmd.size() + 1);
    for (std::string& arg : cmd)
        argv.push_back(arg.data());
    argv.push_back(nullptr);

    // clear screen, and viu draws at the cursor
    const std::string& start = fmt::format("\33[H\33[2J\33[{};{}H", top + 1, left + 1);
    write(STDOUT_FILENO, start.data(), start.size());

    // Not with tiny-process-library, which gives it a process group that can't use the terminal
    const pid_t pid = fork();
    if (pid == 0)
    {
        execvp(argv[0], argv.data());
        _exit(127);
    }
    int status = -1;
    while (pid > 0 && waitpid(pid, &status, 0) < 0 && errno == EINTR)
        ;
    if (status != 0)
        return Err("{} couldn't draw the image logo{}",
                   cmd[0],
                   WIFEXITED(status) && WEXITSTATUS(status) == 127 ? ", is it installed?" : "");

    std::string end = "\33[m";
    // viu's rows of text start at the left edge, except the first one. Insert the padding before them
    if (g_config->image_backend == ImageBackend::Viu && left > 0)
        for (size_t row = 2; row <= height; ++row)
            end += fmt::format("\33[{};1H\33[{}@", top + row, left);
    end += "\33[H";
    write(STDOUT_FILENO, end.data(), end.size());
    return Ok();
}

Result<display::source_t> display::load(const fs::path& ascii_path)
{
    source_t source;
    source.is_image = !g_config->image_logo.empty();
    source.path     = source.is_image ? fs::path(g_config->image_logo) : ascii_path;

    debug("ASCII logo = '{}', image logo = '{}'", ascii_path.string(), g_config->image_logo);

    if (!ascii_path.empty())
    {
        std::vector<source_line_t>& lines = source.is_image ? source.colors_logo : source.logo;
        std::ifstream               file(ascii_path);
        if (file.is_open())
        {
            std::string line;
            while (std::getline(file, line))
                lines.push_back({ .text = line });
        }
        else if (g_config->display_distro)
        {
            debug("can't read '{}', using the built-in logo", ascii_path.string());
            for (const std::string& line : split(ascii_logo, '\n'))
                lines.push_back({ .text = line });
        }
        else
        {
            return Err("can't open the logo file '{}'", ascii_path.string());
        }
    }

    const std::vector<std::string>& layout_lines =
        g_config->args_layout.empty() ? g_config->layout : g_config->args_layout;

    // --logo-only skips the layout, so a malformed tag in it mustn't stop the logo
    if (g_config->args_print_logo_only)
        return Ok(std::move(source));

    for (const std::string& layout_line : layout_lines)
        source.layout.push_back({ .text = layout_line });

    return Ok(std::move(source));
}

Result<std::vector<std::string>> display::render(source_t& source, render_context_t& ctx)
{
    // Every line that can't be parsed or rendered, to show them all at once
    std::vector<std::string> errors;

    // this is just for the ASCII art colors to be added to ${auto}
    for (size_t i = 0; i < source.colors_logo.size(); ++i)
        MUST_OK(eval_line(source.colors_logo[i], LineKind::Logo, i + 1, ctx), errors.push_back(_r.error_v()));

    // stdout is often a pipe, as in `customfetch | lolcat`, so try the other two
    struct winsize win{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &win) != 0 && ioctl(STDERR_FILENO, TIOCGWINSZ, &win) != 0)
        ioctl(STDIN_FILENO, TIOCGWINSZ, &win);
    debug("terminal size = {}x{} cells, {}x{} pixels", win.ws_col, win.ws_row, win.ws_xpixel, win.ws_ypixel);

    // The logo's lines and the columns each one takes
    std::vector<std::string> logo(g_config->logo_padding_top);
    std::vector<size_t>      logo_widths(g_config->logo_padding_top);
    size_t                   max_logo_width = 0;

    if (source.is_image)
    {
        if (win.ws_col == 0 || win.ws_row == 0 || win.ws_xpixel == 0 || win.ws_ypixel == 0)
            return Err("an image logo needs the terminal's size in pixels, which it doesn't tell");

        int image_width, image_height, channels;
        if (!stbi_info(source.path.c_str(), &image_width, &image_height, &channels))
            return Err("can't read the image '{}': {}", source.path.string(), stbi_failure_reason());

        // took math from neofetch in get_term_size() and get_image_size(). seems to work nice
        const double width  = std::max(1, image_width / (win.ws_xpixel / win.ws_col));
        const double height = std::max(1, image_height / (win.ws_ypixel / win.ws_row));

        // Half of the terminal is for the layout, as in neofetch, and the last row for the prompt
        int max_width  = win.ws_col - g_config->logo_padding_left;
        int max_height = win.ws_row - g_config->logo_padding_top - 1;
        if (!g_config->args_print_logo_only)
            (g_config->logo_position == LogoPosition::Top ? max_height : max_width) /= 2;
        const double scale = std::min({ 1.0, std::max(1, max_width) / width, std::max(1, max_height) / height });

        max_logo_width          = std::max(1L, std::lround(width * scale));
        const size_t image_rows = std::max(1L, std::lround(height * scale));

        // Move past the image, since spaces would erase the one that viu draws with text
        logo.resize(logo.size() + image_rows, fmt::format("\33[{}C", max_logo_width));
        logo_widths.resize(logo.size(), max_logo_width);
    }

    for (size_t i = 0; i < source.logo.size(); ++i)
    {
        Result<line_t> res = eval_line(source.logo[i], LineKind::Logo, i + 1, ctx);
        if (!res.ok())
        {
            errors.push_back(std::move(res.error_v()));
            continue;
        }
        line_t& line = res.get();

        if (!ctx.no_colors)
            line.text += NOCOLOR;
        debug("logo line {} = {:?}", i + 1, line.text);

        logo_widths.push_back(str_columns(line.visible));
        max_logo_width = std::max(max_logo_width, logo_widths.back());
        logo.push_back(std::move(line.text));
    }

    std::vector<std::string> layout = eval_layout(source.layout, ctx, errors);
    if (!errors.empty())
        return Err(fmt::to_string(fmt::join(errors, "\n")));
    debug("logo = {} lines, {} columns, layout = {} lines", logo.size(), max_logo_width, layout.size());

    // After the modules ran, so the screen isn't blank meanwhile
    if (source.is_image)
        TRY(draw_image(source.path, max_logo_width, logo.size() - g_config->logo_padding_top));

    if (g_config->args_print_logo_only)
        return Ok(std::move(logo));

    if (g_config->logo_position == LogoPosition::Top ||
        (g_config->logo_position == LogoPosition::Bottom && !source.is_image))
    {
        layout.insert(g_config->logo_position == LogoPosition::Top ? layout.begin() : layout.end(),
                      std::make_move_iterator(logo.begin()),
                      std::make_move_iterator(logo.end()));
        return Ok(std::move(layout));
    }

    const size_t padding = g_config->logo_padding_left;
    size_t       offset  = g_config->offset;
    if (g_config->no_logo)
        offset = 0;
    else if (g_config->offset_perc)
        // Without a terminal, it's a percentage of the classic 80 columns
        offset = calc_perc(
            *g_config->offset_perc, win.ws_col != 0 ? win.ws_col : 80, static_cast<int>(max_logo_width + padding));

    std::vector<std::string> lines(std::max(logo.size(), layout.size()));
    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::string& line = lines[i];
        line.append(padding, ' ');
        if (i < logo.size())
            line += logo[i];

        if (i < layout.size())
        {
            line.append(max_logo_width - (i < logo.size() ? logo_widths[i] : 0) + offset, ' ');
            line += layout[i];
            if (!ctx.no_colors)
                line += NOCOLOR;
        }
    }

    return Ok(std::move(lines));
}

void display::print(const std::vector<std::string>& render_result, const bool redraw)
{
    std::string out;

    // Mode 2026 (synchronized output) shows the frame only once it's whole. Terminals without it ignore it
    if (redraw)
        out += "\033[?2026h\033[0m\033[H\033[J";

    for (const std::string& str : render_result)
    {
        out += str;
        out += '\n';
    }

    if (redraw)
        out += "\033[?2026l";

    // One write, so a terminal doesn't draw a frame half cleared
    fmt::print("{}", out);
    std::fflush(stdout);
}
