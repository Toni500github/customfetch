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

#ifndef _CLI_HPP_
#define _CLI_HPP_

// Option parsing, and the lists printed instead of the fetch (cli.cpp)

#include <filesystem>
#include <string>

// ------------------------------
// Functions
// ------------------------------

/**
 * First pass over the options, before Config is constructed. Only looks for -C, and dies if its file doesn't exist
 * @param argc The argument count from main()
 * @param argv The arguments from main()
 * @param config_dir The config folder, where the default config.toml is
 * @return The config file to load
 **/
// NOLINTNEXTLINE(modernize-avoid-c-arrays)
std::filesystem::path parse_config_path(int argc, char* argv[], const std::filesystem::path& config_dir);

/**
 * Second pass over the options, applying them to g_config before the config file is loaded.
 * Exits for --help, --version, --how-it-works, --gen-config, invalid options and arguments that aren't options
 * @param argc The argument count from main()
 * @param argv The arguments from main()
 * @return false on an option it doesn't handle
 **/
bool parseargs(int argc, char* argv[]);  // NOLINT(modernize-avoid-c-arrays)

// Print all modules you can put in $<> as a tree
void modules_list();

/**
 * Print the names of the ASCII logos in a folder, which -d takes. Dies if it can't be accessed
 * @param data_dir The folder, usually data-dir/ascii
 **/
void list_logos(const std::string& data_dir);

#endif  // _CLI_HPP_
