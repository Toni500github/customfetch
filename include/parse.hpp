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

#ifndef _PARSE_HPP_
#define _PARSE_HPP_

// Strings parsed once for the renderer, which aren't part of the plugin API

#include <memory>
#include <string>
#include <string_view>

#include "libcufetch/common.hh"
#include "libcufetch/parse.hh"
#include "util/result.hpp"

// ------------------------------
// Types
// ------------------------------

// The parsed tree, defined in libcufetch/ast.hh
struct node_list_t;

// ------------------------------
// Classes
// ------------------------------

// A string with tags parsed once, to evaluate as often as needed, as the live mode does on every frame
class EXPORT ParsedString
{
public:
    ~ParsedString();
    ParsedString(ParsedString&&) noexcept;
    ParsedString& operator=(ParsedString&&) noexcept;
    ParsedString(const ParsedString&)            = delete;
    ParsedString& operator=(const ParsedString&) = delete;

    /**
     * Parse a line, with the sep-reset resets if it's a layout line
     * @param input The line
     * @param kind What the line is part of
     * @param modules The modules its tags can query, the ones Eval()'s context has
     * @return The parsed line, else an error for a malformed tag
     **/
    static Result<ParsedString> Parse(std::string_view input, LineKind kind, const module_map_t& modules);

    /**
     * Evaluate the tags
     * @param ctx The render the line is part of. A logo line adds its colors to the ${auto} ones
     * @return The line, else an error for a tag that can't be rendered, which fails the render
     **/
    Result<line_t> Eval(render_context_t& ctx) const;

private:
    std::unique_ptr<node_list_t> m_nodes;

    // What the line is part of
    LineKind m_kind = LineKind::Logo;

    // The sep-reset resets were added, so a parse() from a module on this line adds none
    bool m_no_more_reset = false;

    // Without a tree, so only Parse() makes one
    ParsedString();
};

#endif  // _PARSE_HPP_
