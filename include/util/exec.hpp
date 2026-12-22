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

#ifndef _UTIL_EXEC_HPP_
#define _UTIL_EXEC_HPP_

// Running commands

#include <string>
#include <vector>

#include "libcufetch/common.hh"
#include "util/result.hpp"

/**
 * Run a command (no shell) and read its output, without the trailing newline
 * @param cmd The program and its arguments
 * @param use_stderr Read stderr instead of stdout
 * @return The output. An error only if the command failed and printed nothing, since some print their
 *         version and exit with 1 (`dwm -v`, `st -v`)
 **/
EXPORT Result<std::string> read_exec(const std::vector<std::string>& cmd, bool use_stderr = false);

/**
 * read_exec() for a program's version, kept in <cache dir>/versions until the program's file changes
 * @param cmd The program, by name or absolute path, then at least a flag like --version
 * @param use_stderr Read stderr instead of stdout
 * @return As read_exec()
 **/
EXPORT Result<std::string> read_version_exec(const std::vector<std::string>& cmd, bool use_stderr = false);

#endif  // _UTIL_EXEC_HPP_
