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

#include "packages.hh"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "config.hpp"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "switch_fnv1a.hpp"
#include "util/paths.hpp"

static size_t get_num_count_dir(const std::string_view path)
{
    if (!fs::exists(path))
    {
        debug("no packages from '{}', which doesn't exist", path);
        return 0;
    }

    const auto& dir_iter = fs::directory_iterator{ path };

    const size_t ret =
        std::count_if(begin(dir_iter), end(dir_iter), [](const auto& entry) { return entry.is_directory(); });
    debug("{} packages in '{}'", ret, path);
    return ret;
}

static size_t get_num_lines_file(const std::string& path, const std::string_view prefix)
{
    size_t        ret = 0;
    std::ifstream f(path);
    if (!f.is_open())
    {
        debug("no packages from '{}', which can't be opened", path);
        return 0;
    }

    std::string line;
    while (std::getline(f, line))
    {
        if (line.starts_with(prefix))
            ret++;
    }

    debug("{} packages in '{}'", ret, path);
    return ret;
}

#define ADD_PKGS_COUNT(pkgman) \
    if (pkgs_count.pkgman > 0) \
        ret += fmt::format("{} ({}), ", pkgs_count.pkgman, #pkgman);

Result<std::string> get_all_pkgs()
{
    std::string           ret;
    pkgs_managers_count_t pkgs_count;

    for (const std::string& name : g_config->pkgs_managers)
    {
        switch (fnv1a32::hash(name))
        {
            case "pacman"_fnv1a32:
                for (const std::string& str : g_config->pacman_dirs)
                    pkgs_count.pacman += get_num_count_dir(expand_var(str));
                ADD_PKGS_COUNT(pacman);
                break;

            case "flatpak"_fnv1a32:
                for (const std::string& str : g_config->flatpak_dirs)
                    pkgs_count.flatpak += get_num_count_dir(expand_var(str));
                ADD_PKGS_COUNT(flatpak);
                break;

            case "dpkg"_fnv1a32:
                for (const std::string& str : g_config->dpkg_files)
                    pkgs_count.dpkg += get_num_lines_file(expand_var(str), "Status: install ok installed");
                ADD_PKGS_COUNT(dpkg);
                break;

            case "apk"_fnv1a32:
                for (const std::string& str : g_config->apk_files)
                    pkgs_count.apk += get_num_lines_file(expand_var(str), "C:Q");
                ADD_PKGS_COUNT(apk);
                break;

            default: break;
        }
    }

    if (ret.empty())
        return Err("no packages found for os.pkgs.pkg-managers");

    ret.erase(ret.length() - 2);  // remove last ", "

    return Ok(ret);
}

#undef ADD_PKGS_COUNT
