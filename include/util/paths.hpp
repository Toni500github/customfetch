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

#ifndef _UTIL_PATHS_HPP_
#define _UTIL_PATHS_HPP_

// Directories and path lookup

#include <filesystem>
#include <string>
#include <string_view>

#include "libcufetch/common.hh"
#include "util/result.hpp"

namespace fs = std::filesystem;

/**
 * Expand a leading '~' (alone or before a '/') to the home directory, and $NAME or ${NAME}
 * to the environment variable's value. Unset variables are left as they are
 * @param ret The string to expand
 **/
EXPORT std::string expand_var(std::string ret);

/**
 * Find a file in one of the directories of a ':'-separated environment variable (PATH, XDG_DATA_DIRS, ...)
 * @param relative_path The path to look for, relative to each directory
 * @param env The environment variable's name, without $
 * @param mode Mode bits the file must have, from sys/stat.h,
 *             such as S_IXUSR for executables or S_IFDIR for directories
 * @return The first full path found, else UNKNOWN
 **/
EXPORT std::string get_relative_path(const std::string_view relative_path, const char* env, const long long mode);

/**
 * Find a command in $PATH, like `which`
 * @param command The command to look up
 * @return The full path of the executable, else UNKNOWN
 **/
EXPORT std::string which(const std::string_view command);

/**
 * Find a file in $XDG_DATA_DIRS, or in /usr/local/share and /usr/share if it's unset or empty
 * @param file The file to look up, relative to each directory
 * @return The full path, else UNKNOWN
 **/
EXPORT std::string get_data_path(const std::string_view file);

/**
 * Find a directory in $XDG_DATA_DIRS, or in /usr/local/share and /usr/share if it's unset or empty
 * @param dir The directory to look up, relative to each directory
 * @return The full path, else UNKNOWN
 **/
EXPORT std::string get_data_dir(const std::string_view dir);

/**
 * Get the user's home directory
 * @return $HOME, else the passwd entry's. An error if there's neither
 **/
EXPORT Result<fs::path> get_home_dir();

/**
 * Get the user config directory
 * @return $XDG_CONFIG_HOME, else ~/.config. An error if there's no home directory
 **/
EXPORT Result<fs::path> get_home_config_dir();

/**
 * Get customfetch's config directory, where "config.toml" is
 * @return get_home_config_dir() / "customfetch"
 **/
EXPORT Result<fs::path> get_config_dir();

/**
 * Get the user cache directory
 * @return $XDG_CACHE_HOME, else ~/.cache. An error if there's no home directory
 **/
EXPORT Result<fs::path> get_home_cache_dir();

/**
 * Get customfetch's cache directory
 * @return get_home_cache_dir() / "customfetch"
 **/
EXPORT Result<fs::path> get_cache_dir();

#endif  // _UTIL_PATHS_HPP_
