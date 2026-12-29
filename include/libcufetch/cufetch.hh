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

#ifndef _CUFETCH_HH_
#define _CUFETCH_HH_

// Modules: what $<module.submodule> tags query, and their registry

#include <functional>
#include <string>
#include <variant>
#include <vector>

#include "libcufetch/common.hh"
#include "libcufetch/parse.hh"
#include "util/result.hpp"

// ------------------------------
// Types
// ------------------------------

// A part of a module's path. Any of them can have an argument, as in `disk(/).used(GiB)`
struct module_arg_t
{
    // This part of the path ("disk", "used")
    std::string name;

    // Its argument, between the parentheses ("/", "GiB"), or empty
    std::string value;
};

// An amount of bytes, as a module's value
struct data_amount_t
{
    double bytes;

    // The unit to show it in ("GiB"), as a number without the unit after it. Empty for the best one of byte-units
    std::string unit{};
};

// A percentage, as a module's value. Shown with a '%' and in the good, normal or bad color of percentage-colors
struct percentage_t
{
    double value;
    double total;

    // A high percentage is good, as for the free space
    bool invert = false;
};

// What a module's handler can return. The renderer writes it as text: a floating-point number with the decimals of the
// config, a bool as "true" or "false". For anything else, format it as a string
using module_value_t = std::variant<std::string,
                                    bool,
                                    char,
                                    int,
                                    unsigned int,
                                    long,
                                    unsigned long,
                                    long long,
                                    unsigned long long,
                                    float,
                                    double,
                                    data_amount_t,
                                    percentage_t>;

// Struct used in modules callback functions (handler in module_t)
struct callback_info_t
{
    // The parts of the module's path, with their arguments, as written in the tag. At least one, but maybe fewer than
    // the module's name has, since an escaped dot doesn't split them
    const std::vector<module_arg_t>& module_args;

    // The line the tag is in, to parse more tags, color a percentage or add lines
    eval_state_t& state;
};

/**
 * Main struct for declaring a customfetch module.
 *
 * Submodules are referenced with '.' in their path.
 * Example: $<parent.child> -> parent = `name`, child = `submodules[x].name`.
 *
 * WARN: Do not pass submodules to cf_register_module.
 * It registers recursively and will include them automatically.
 *
 * Real example: $<github.profile.following>
 *   - github = root module
 *   - profile = submodule of github
 *   - following = submodule of profile
 *
 * The handler is executed when the module is invoked in the layout.
 * If it's NULL, it returns "(unknown/invalid module)".
 * If it returns an Err, the whole layout line is dropped.
 *
 * Code example:
 * module_t submodule_foo = {"idk", "description", "example output", {}, submodule_foo_callback};
 * module_t foo = {"foo", "description", "", {std::move(submodule_foo)}, foo_callback};
 * cf_register_module(foo); // you can call $<foo> and $<foo.idk> from the layout.
 **/
struct module_t
{
    // The name of this part of the path. cf_register_module() prefixes the parents' names, so a dotted name
    // without submodules registers that full path as-is
    std::string name;

    // What it shows. Printed by --list-modules
    std::string description;

    // What it may print, or empty. Printed by --list-modules
    std::string example;

    // Use std::move() for efficiency when adding.
    std::vector<module_t> submodules;

    // Returns the value, or an Err to drop the line. It can be a function that returns the Result of any type in
    // module_value_t, e.g. a Result<int>. Without one the module only groups its submodules ("(group)" in
    // --list-modules). Several threads can call it at the same time, for tags on different lines
    std::function<Result<module_value_t>(const callback_info_t*)> handler;
};

// ------------------------------
// Functions
// ------------------------------

// C ABI is needed to prevent symbol mangling, but we don't actually need C compatibility,
// so we ignore this warning about return types that are potentially incompatible with C.
#ifdef __clang__
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wreturn-type-c-linkage"
#endif

/**
 * Register a module, and its submodules, to customfetch.
 * It replaces a core module with the same name. One that another plugin already registered is skipped with a warning
 * @param module The root module
 **/
APICALL EXPORT void cf_register_module(const module_t& module);

#endif  // _CUFETCH_HH_
