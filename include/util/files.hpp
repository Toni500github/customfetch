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

#ifndef _UTIL_FILES_HPP_
#define _UTIL_FILES_HPP_

// Reading values out of files

#include <sys/types.h>

#include <cstddef>
#include <fstream>
#include <string>
#include <string_view>

#include "libcufetch/common.hh"

/**
 * Read the first line of a file, usually one in /sys
 * @param path The file to read
 * @param report_error Print an error if the file can't be opened
 * @return The line without its newline, else UNKNOWN
 **/
EXPORT std::string read_by_syspath(const std::string_view path, bool report_error = false);

/**
 * Take the value of a "key=value" line, without quotes or double quotes, and count it.
 * Used while reading a file line by line, to stop once every wanted value is found
 * @param iter_index The number of values found so far, incremented
 * @param line The line read
 * @param str Where the value goes
 * @param amount Where the value starts in `line` (e.g. "NAME="_len)
 **/
EXPORT void get_file_value(u_short& iter_index, const std::string_view line, std::string& str, const size_t& amount);

/**
 * Read the next printable string of a binary file, like `strings` does, one at a time
 * @param f The file, opened in binary mode
 * @param ret Set to the string if it's at least 4 characters long
 * @return false at the end of the file
 * @example
 *  std::ifstream f(exec_path, std::ios::binary);
 *  std::string   line;
 *  while (read_binary_file(f, line))
 *  {
 *      if (line == "using GTK+-%d.%d.%d.")
 *          return true;
 *      ret = line;  // the line before is the version
 *  }
 **/
EXPORT bool read_binary_file(std::ifstream& f, std::string& ret);

/**
 * Check from its magic bytes if a file is an image: PNG, JPEG, GIF, BMP or TIFF
 * @param bytes The first bytes of the file, at least 8
 **/
EXPORT bool is_file_image(const unsigned char* bytes);

#endif  // _UTIL_FILES_HPP_
