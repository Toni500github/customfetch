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

#ifndef _AST_HH_
#define _AST_HH_

// The node tree a string with tags parses into, before it's evaluated

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "libcufetch/cufetch.hh"
#include "libcufetch/parse.hh"
#include "util/result.hpp"

// ------------------------------
// Types
// ------------------------------

struct node_t;

// The nodes of a string, or of one part of a tag. Plain text, the common case, is only `text` and needs no vector
struct node_list_t
{
    // The whole content when `nodes` is empty, else empty
    std::string text;

    // In order, when there's a tag
    std::vector<node_t> nodes;
};

// escapes already resolved
struct text_node_t
{
    std::string text;
};

// ${color}
struct color_node_t
{
    // The color, e.g. "red" or "!#ff0000"
    node_list_t name;
};

// A module path split for the lookup and the handler. Not copyable, since its parts point at each other
struct module_path_t
{
    module_path_t()                                = default;
    module_path_t(module_path_t&&)                 = default;
    module_path_t& operator=(module_path_t&&)      = default;
    module_path_t(const module_path_t&)            = delete;
    module_path_t& operator=(const module_path_t&) = delete;

    std::string                name;              // "disk.mountdir", for the lookup
    std::vector<module_args_t> args;              // one per part, e.g. "disk(/)", linked to each other
    const module_t*            module = nullptr;  // looked up when split, null if there's no such module
};

// $<module.name>
struct module_node_t
{
    // Split when parsed if it's plain text, else after its tags each time it's evaluated. A plain path that
    // can't be split stays a node_list_t, so its error comes from evaluating it, as with tags
    std::variant<module_path_t, node_list_t> path;
};

// $(cmd), $(!...)
struct command_node_t
{
    node_list_t command;

    // $(!cmd): its output doesn't count in the line's width
    bool hidden;
};

// The operator of a conditional tag
enum class CompareOp : std::uint8_t
{
    // Compare text
    Equal,
    NotEqual,

    // Compare numbers
    Less,
    LessEqual,
    Greater,
    GreaterEqual
};

// $[a,op,b,then,else]
struct conditional_node_t
{
    node_list_t lhs, rhs, then_branch, else_branch;
    CompareOp   op;
};

// $%value,total%
struct percentage_node_t
{
    node_list_t value, total;

    // $%!value,total%: a high percentage is good
    bool invert;
};

// A text or a tag
struct node_t
{
    // The rare tags with several parts are boxed, so they don't make every node as big as them
    std::variant<text_node_t,
                 color_node_t,
                 module_node_t,
                 command_node_t,
                 std::unique_ptr<conditional_node_t>,
                 std::unique_ptr<percentage_node_t>>
        value;

    size_t pos;  // offset in the source, for errors
};

// ------------------------------
// Functions
// ------------------------------

/**
 * Parse a string with tags into nodes, looking up the modules of its plain module paths
 * @param src The string
 * @param modules The modules its tags can query
 * @return The nodes, else an error starting with the offset of the malformed tag
 **/
Result<node_list_t> parse_ast(std::string_view src, const module_map_t& modules);

/**
 * Split a module path into its lookup name and its parts with their arguments
 * @param path The path with its tags evaluated, e.g. "disk(/).used(GiB)"
 * @param res Where the split path goes. It must start empty
 * @return An error for a missing ')'
 **/
Result<> split_module_path(std::string_view path, module_path_t& res);

#endif  // _AST_HH_
