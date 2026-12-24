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

#include <cstddef>
#include <cstdio>
#include <string>

#include "platform.hpp"

#if CF_MACOS
#  include <util.h>
#else
#  include <pty.h>
#endif

#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <system_error>
#include <vector>

#include "config.hpp"
#include "core_modules.hh"
#include "fmt/format.h"
#include "parse.hpp"
#include "platform.hpp"
#include "stb_image.h"
#include "utf8/checked.h"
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
        debug("ascii-logo-variant: {} doesn't exist", variant);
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
        debug("checking path in {}: {}", __func__, path);
        if (fs::exists(path, ec))
            return path;
    }

    if (const Result<std::string>& name = os_name(nullptr); name.ok())
    {
        const std::string path = distro_art(str_tolower(name.get()));
        debug("checking path in {}: {}", __func__, path);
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

// Evaluate the layout's lines. A module that failed drops its line, one that added lines replaces it with them
static Result<std::vector<std::string>> eval_layout(const std::vector<ParsedString>& lines, render_context_t& ctx)
{
    std::vector<std::string> layout;
    layout.reserve(lines.size());

    for (const ParsedString& parsed : lines)
    {
        Result<line_t> res = parsed.Eval(ctx);
        TRY(res);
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

    return Ok(std::move(layout));
}

static Result<std::vector<std::string>> render_with_image(render_context_t&                ctx,
                                                          const std::vector<ParsedString>& layout_lines,
                                                          const fs::path&                  path,
                                                          const std::uint16_t              font_width,
                                                          const std::uint16_t              font_height,
                                                          const std::uint16_t              term_width)
{
    int image_width, image_height, channels;

    // load the image and get its width and height
    unsigned char* img = stbi_load(path.c_str(), &image_width, &image_height, &channels, 0);

    if (!img)
        return Err("Unable to load image '{}'", path.string());

    stbi_image_free(img);

    std::vector<std::string> layout = TRY_GET(eval_layout(layout_lines, ctx));

    // took math from neofetch in get_term_size() and get_image_size(). seems to work nice
    const size_t width  = std::max(1, image_width / font_width);
    const size_t height = std::max(1, image_height / font_height);
    const size_t left   = g_config->logo_padding_left;
    const size_t top    = g_config->logo_padding_top;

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

    if (g_config->logo_position == LogoPosition::Top)
    {
        layout.insert(layout.begin(), top + height, "");
        return Ok(std::move(layout));
    }

    const unsigned int offset = g_config->offset_perc
                                    ? calc_perc(*g_config->offset_perc, term_width, static_cast<int>(left + width))
                                    : g_config->offset;

    // Spaces would erase the image that viu draws with text
    for (std::string& str : layout)
        str.insert(0, fmt::format("\33[{}C", left + width + offset));

    // So the prompt ends up below the image
    if (layout.size() < top + height)
        layout.resize(top + height);

    return Ok(std::move(layout));
}

Result<display::source_t> display::load(const fs::path& ascii_path, const module_map_t& module_map)
{
    source_t source;
    source.is_image = !g_config->image_logo.empty();
    source.path     = source.is_image ? fs::path(g_config->image_logo) : ascii_path;

    debug("display::load ascii_path = {}, image = {}", ascii_path.string(), g_config->image_logo);

    if (!ascii_path.empty())
    {
        std::vector<ParsedString>& lines = source.is_image ? source.colors_logo : source.logo;
        std::ifstream              file(ascii_path);
        if (file.is_open())
        {
            std::string line;
            while (std::getline(file, line))
                lines.push_back(TRY_GET(ParsedString::Parse(line, LineKind::Logo, module_map)));
        }
        else if (g_config->display_distro)
        {
            debug("can't read {}, using the built-in logo", ascii_path.string());
            for (const std::string& line : split(ascii_logo, '\n'))
                lines.push_back(TRY_GET(ParsedString::Parse(line, LineKind::Logo, module_map)));
        }
        else
        {
            return Err("Could not open logo file '{}'", ascii_path.string());
        }
    }

    const std::vector<std::string>& layout_lines =
        g_config->args_layout.empty() ? g_config->layout : g_config->args_layout;

    // --logo-only skips the layout, so a malformed tag in it mustn't stop the logo
    if (g_config->args_print_logo_only)
        return Ok(std::move(source));

    for (unsigned int i = 0; i < g_config->layout_padding_top; i++)
        source.layout.push_back(TRY_GET(ParsedString::Parse("", LineKind::Layout, module_map)));
    for (const std::string& layout_line : layout_lines)
        source.layout.push_back(TRY_GET(ParsedString::Parse(layout_line, LineKind::Layout, module_map)));

    return Ok(std::move(source));
}

Result<std::vector<std::string>> display::render(const source_t& source, render_context_t& ctx)
{
    std::vector<std::string> ascii_art{}, layout;

    debug("display::render path = {}", source.path.string());

    // this is just for the ASCII art colors to be added to ${auto}
    for (const ParsedString& line : source.colors_logo)
        TRY(line.Eval(ctx));

    std::vector<size_t> pure_ascii_art_lens;
    size_t              max_line_length = 0;

    // stdout is often a pipe, as in `customfetch | lolcat`, so try the other two
    struct winsize win{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &win) != 0 && ioctl(STDERR_FILENO, TIOCGWINSZ, &win) != 0)
        ioctl(STDIN_FILENO, TIOCGWINSZ, &win);

    // Without a terminal, a percentage offset is of the classic 80 columns
    const std::uint16_t term_width = win.ws_col != 0 ? win.ws_col : 80;

    if (source.is_image)
    {
        if (win.ws_col == 0 || win.ws_row == 0 || win.ws_xpixel == 0 || win.ws_ypixel == 0)
            return Err("An image logo needs the terminal's size in pixels, which it doesn't tell");
        const std::uint16_t font_width  = win.ws_xpixel / win.ws_col;
        const std::uint16_t font_height = win.ws_ypixel / win.ws_row;

        return render_with_image(ctx, source.layout, source.path, font_width, font_height, term_width);
    }

    for (unsigned int i = 0; i < g_config->logo_padding_top; i++)
    {
        pure_ascii_art_lens.push_back(0);
        ascii_art.emplace_back("");
    }

    for (const ParsedString& parsed : source.logo)
    {
        Result<line_t> res = parsed.Eval(ctx);
        TRY(res);
        line_t&      line        = res.get();
        std::string& ascii_art_s = line.text;

        if (!ctx.no_colors)
            ascii_art_s += NOCOLOR;

        ascii_art.push_back(ascii_art_s);
        const size_t pure_output_len = utf8::distance(line.visible.begin(), line.visible.end());

        if (pure_output_len > max_line_length)
            max_line_length = pure_output_len;

        pure_ascii_art_lens.push_back(pure_output_len);
        debug("ascii_art_s = {}", ascii_art_s);
    }

    if (g_config->args_print_logo_only)
        return Ok(std::move(ascii_art));

    layout = TRY_GET(eval_layout(source.layout, ctx));

    if (g_config->logo_position != LogoPosition::Left)
    {
        if (!ascii_art.empty())
            layout.insert(g_config->logo_position == LogoPosition::Top ? layout.begin() : layout.end(),
                          ascii_art.begin(),
                          ascii_art.end());
        return Ok(std::move(layout));
    }

    const int          logo_width = static_cast<int>(max_line_length + g_config->logo_padding_left);
    const unsigned int offset =
        g_config->offset_perc ? calc_perc(*g_config->offset_perc, term_width, logo_width) : g_config->offset;

    size_t i;
    for (i = 0; i < layout.size(); i++)
    {
        size_t origin = g_config->logo_padding_left;

        // The user-specified offset to be put before the logo
        for (size_t j = 0; j < g_config->logo_padding_left; ++j)
            layout.at(i).insert(0, " ");

        if (i < ascii_art.size())
        {
            layout.at(i).insert(origin, ascii_art.at(i));
            origin += ascii_art.at(i).length();
        }

        const size_t spaces = (max_line_length + (g_config->no_logo ? 0 : offset)) -
                              (i < ascii_art.size() ? pure_ascii_art_lens.at(i) : 0);

        debug("spaces: {}", spaces);

        for (size_t j = 0; j < spaces; j++)
            layout.at(i).insert(origin, " ");

        if (!ctx.no_colors)
            layout.at(i) += NOCOLOR;
    }

    for (; i < ascii_art.size(); ++i)
    {
        std::string line(g_config->logo_padding_left, ' ');
        line += ascii_art.at(i);

        layout.push_back(line);
    }

    return Ok(std::move(layout));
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
