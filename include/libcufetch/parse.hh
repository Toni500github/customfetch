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

#ifndef _PARSE_HH_
#define _PARSE_HH_

// The tag parser, which plugins can call from their module handlers

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "libcufetch/common.hh"
#include "util/color.hpp"

// C ABI is needed to prevent symbol mangling, but we don't actually need C compatibility,
// so we ignore this warning about return types that are potentially incompatible with C.
#ifdef __clang__
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wreturn-type-c-linkage"
#endif

// ------------------------------
// Types
// ------------------------------

struct module_t;

// The registered modules, by full dotted name
using module_map_t = std::unordered_map<std::string, const module_t&>;

// What a line is part of, which decides how its tags behave
enum class LineKind : std::uint8_t
{
    Logo,   // its colors are the ones ${auto} picks from
    Layout  // a module that fails drops it
};

// A color the logo used, which ${auto} picks from
struct logo_color_t
{
    // As the tag wrote it, which tells two colors apart
    std::string value;

    // Resolved, so ${auto} doesn't read it again
    style_t style;
};

// What every line of a render shares. Live mode keeps the same one across frames
struct render_context_t
{
    // The modules the tags can query
    const module_map_t& modules;

    // The colors ${auto} picks from, the logo's in order of first use. Evaluating the logo fills it
    std::vector<logo_color_t> auto_colors{};

    // --no-color: color tags output nothing
    bool no_colors = false;

    // --disallow-command-tag: a $(cmd) fails the render instead of running
    bool no_commands = false;
};

// An evaluated line
struct line_t
{
    // What it prints, with ANSI escapes
    std::string text;

    // What a logo line shows, without escapes, for its width. Empty for a layout line
    std::string visible;

    // A module on this layout line failed, so the line is dropped
    bool hidden = false;

    // Lines that replace this one, e.g. one per disk from auto.disk
    std::vector<std::string> extra_lines{};
};

// The line a tag is evaluated in. Module handlers get it to parse more tags, color a percentage or add lines
struct eval_state_t
{
    // The render the line is part of
    render_context_t& ctx;

    // Where `hidden` and `extra_lines` go
    line_t& line;

    // What the line is part of
    LineKind kind;

    // Why a parse() or get_and_color_percentage() for this line failed, e.g. a malformed tag. It fails the render
    // once the handler returns
    std::string error{};
};

// ------------------------------
// Functions
// ------------------------------

/**
 * Parse and evaluate the tags of a string, from a module handler.
 * Documentation on formatting is in the flag -w or the customfetch.1 manual.
 * @param input The string to parse
 * @param state The line the handler's tag is in. A tag that can't be parsed or rendered sets its error
 * @return The parsed string, with ANSI escapes. Empty on an error
 **/
APICALL EXPORT std::string parse(const std::string& input, eval_state_t& state);

/**
 * Create a colored percentage from parse()
 * @param n1 The first number
 * @param n2 The second number
 * @param state The line the handler's tag is in. An invalid percentage-colors color sets its error
 * @param invert Is the result high number bad or good?
 * @return The colored percentage with ending %. Empty on an error
 **/
APICALL EXPORT std::string get_and_color_percentage(const float   n1,
                                                    const float   n2,
                                                    eval_state_t& state,
                                                    const bool    invert = false);

#endif  // _PARSE_HH_
