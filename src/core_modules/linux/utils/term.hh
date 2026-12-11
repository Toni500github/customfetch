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

#ifndef _TERM_HH_
#define _TERM_HH_

// Terminal emulator versions, for $<user.terminal.version>

#include <string>
#include <string_view>

/**
 * Run `<term> --version` (or -v) and read its output
 * @param term The terminal's executable
 * @param ret Set to the output
 * @param _short Use -v instead of --version
 * @param _stderr Read stderr instead of stdout
 **/
void get_term_version_exec(const std::string_view term, std::string& ret, bool _short = false, bool _stderr = false);

/**
 * Get Konsole's version from $KONSOLE_VERSION, else from get_term_version_exec()
 * @param ret Set to the version (or the command's output)
 * @return false if it had to run konsole
 **/
bool fast_detect_konsole_ver(std::string& ret);

/**
 * Read st's version out of its executable, else from get_term_version_exec()
 * @param ret Set to the version (or the command's output)
 * @return false if it had to run st
 **/
bool fast_detect_st_ver(std::string& ret);

#endif  // _TERM_HH_
