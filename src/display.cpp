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
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

#include "config.hpp"
#include "core_modules.hh"
#include "fmt/format.h"
#include "parse.hpp"
#include "platform.hpp"
#include "stb_image.h"
#include "tiny-process-library/process.hpp"
#include "utf8/checked.h"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/strings.hpp"
#include "util/term.hpp"

std::string display::detect_distro()
{
    if (!g_config->args_custom_distro.empty())
    {
        return fmt::format("{}/ascii/{}.txt", g_config->data_dir, g_config->args_custom_distro);
    }
    else
    {
        std::string format;
        if (const Result<std::string>& id = os_name_id(nullptr); id.ok())
        {
            format = fmt::format("{}/ascii/{}.txt", g_config->data_dir, str_tolower(id.get()));
            debug("checking path in {}: {}", __func__, format);
            if (fs::exists(format))
                return format;
        }

        if (const Result<std::string>& name = os_name(nullptr); name.ok())
        {
            format = fmt::format("{}/ascii/{}.txt", g_config->data_dir, str_tolower(name.get()));
            debug("checking path in {}: {}", __func__, format);
            if (fs::exists(format))
                return format;
        }
    }

#if CF_ANDROID
    return g_config->data_dir + "/ascii/android.txt";
#elif CF_MACOS
    return g_config->data_dir + "/ascii/mac.txt";
#else
    return g_config->data_dir + "/ascii/linux.txt";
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
                                                          const std::uint16_t              font_height)
{
    int image_width, image_height, channels;

    // load the image and get its width and height
    unsigned char* img = stbi_load(path.c_str(), &image_width, &image_height, &channels, 0);

    if (!img)
        return Err("Unable to load image '{}'", path.string());

    stbi_image_free(img);
    if (display::g_ascii_logo_fd != -1)
    {
        remove(path.c_str());
        close(display::g_ascii_logo_fd);
        display::g_ascii_logo_fd = -1;
    }

    std::vector<std::string> layout = TRY_GET(eval_layout(layout_lines, ctx));

    // took math from neofetch in get_term_size() and get_image_size(). seems to work nice
    const size_t width  = image_width / font_width;
    const size_t height = image_height / font_height;

    // An image logo at the bottom is drawn as on the left
    if (g_config->args_image_backend == ImageBackend::Kitty)
        TinyProcessLib::Process({ "kitty",
                                  "+kitten",
                                  "icat",
                                  "--align",
                                  g_config->logo_position == LogoPosition::Top ? "center" : "left",
                                  "--place",
                                  fmt::format("{}x{}@0x0", width, height),
                                  path.string() });
    else
        TinyProcessLib::Process(
            { "viu", "-t", "-w", fmt::to_string(width), "-h", fmt::to_string(height), path.string() });

    if (g_config->logo_position == LogoPosition::Top)
    {
        for (size_t _ = 0; _ < height + g_config->layout_padding_top; ++_)
            layout.insert(layout.begin(), "");

        return Ok(std::move(layout));
    }

    const unsigned int offset =
        g_config->offset_perc ? calc_perc(*g_config->offset_perc, static_cast<int>(width), 0) : g_config->offset;

    for (std::string& str : layout)
        for (size_t _ = 0; _ < width + offset; ++_)
            str.insert(0, " ");

    return Ok(std::move(layout));
}

Result<display::source_t> display::load(const fs::path& path, const module_map_t& module_map)
{
    source_t source;
    source.path = path;

    debug("display::load path = {}", path.string());

    std::ifstream file;
    if (!g_config->args_disable_source)
    {
        file.open(path.string(), std::ios::binary);
        if (!file.is_open())
            return Err("Could not open logo file '{}'", path.string());

        // first check if the file is an image
        // without even using the same library that "file" uses
        // No extra bloatware nice
        std::array<unsigned char, 32> buffer;
        file.read(reinterpret_cast<char*>(&buffer.at(0)), buffer.size());
        source.is_image = is_file_image(buffer.data());
        file.clear();
        file.seekg(0);
        if (source.is_image && g_config->args_image_backend == ImageBackend::None)
            return Err("'{}' is an image, which needs --image-backend kitty or viu", path.string());
    }

    const std::vector<std::string>& layout_lines =
        g_config->args_layout.empty() ? g_config->layout : g_config->args_layout;

    std::string line;
    if (source.is_image)
    {
        if (!g_config->display_distro)
        {
            std::string distro_path{ display::detect_distro() };
            if (!g_config->ascii_logo_type.empty())
            {
                const size_t pos = distro_path.rfind('.');

                if (pos != std::string::npos)
                    distro_path.insert(pos, "_" + g_config->ascii_logo_type);
                else
                    distro_path += "_" + g_config->ascii_logo_type;
            }

            debug("{} distro_path = {}", __FUNCTION__, distro_path);

            std::ifstream distro_file(distro_path);
            while (std::getline(distro_file, line))
                source.distro_logo.push_back(TRY_GET(ParsedString::Parse(line, LineKind::Logo, module_map)));
        }

        for (const std::string& layout_line : layout_lines)
            source.layout.push_back(TRY_GET(ParsedString::Parse(layout_line, LineKind::Layout, module_map)));
        return Ok(std::move(source));
    }

    if (display::g_ascii_logo_fd != -1)
    {
        remove(path.c_str());
        close(display::g_ascii_logo_fd);
        display::g_ascii_logo_fd = -1;
    }

    while (std::getline(file, line))
        source.logo.push_back(TRY_GET(ParsedString::Parse(line, LineKind::Logo, module_map)));

    // --logo-only skips the layout, so a malformed tag in it mustn't stop the logo
    if (g_config->args_print_logo_only)
        return Ok(std::move(source));

    for (uint i = 0; i < g_config->layout_padding_top; i++)
        source.layout.push_back(TRY_GET(ParsedString::Parse("", LineKind::Layout, module_map)));
    for (const std::string& layout_line : layout_lines)
        source.layout.push_back(TRY_GET(ParsedString::Parse(layout_line, LineKind::Layout, module_map)));

    return Ok(std::move(source));
}

Result<std::vector<std::string>> display::render(const source_t& source, render_context_t& ctx)
{
    std::vector<std::string> ascii_art{}, layout;

    debug("display::render path = {}", source.path.string());

    // this is just for the distro colors to be added to ${auto}
    for (const ParsedString& line : source.distro_logo)
        TRY(line.Eval(ctx));

    std::vector<size_t> pure_ascii_art_lens;
    size_t              max_line_length = 0;

    struct winsize win;
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &win);

    if (source.is_image)
    {
        // clear screen
        write(STDOUT_FILENO, "\33[H\33[2J", 7);

        const std::uint16_t font_width  = win.ws_xpixel / win.ws_col;
        const std::uint16_t font_height = win.ws_ypixel / win.ws_row;

        // why... why reverse the cardinal coordinates..
        const std::optional<std::pair<int, int>> pos = get_pos();
        fmt::print("\033[{};{}H", pos ? pos->first : 0, pos ? pos->second : 0);

        return render_with_image(ctx, source.layout, source.path, font_width, font_height);
    }

    for (uint i = 0; i < g_config->logo_padding_top; i++)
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

    const unsigned int offset = g_config->offset_perc
                                    ? calc_perc(*g_config->offset_perc, win.ws_col, static_cast<int>(max_line_length))
                                    : g_config->offset;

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

        const size_t spaces = (max_line_length + (g_config->args_disable_source ? 0 : offset)) -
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

void display::print(const std::vector<std::string>& render_result)
{
    for (const std::string& str : render_result)
    {
        fmt::print("{}", str);
        fmt::print("\n");
    }
}
