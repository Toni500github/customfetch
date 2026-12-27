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

#include "registry.hpp"

#include <catch2/catch_amalgamated.hpp>
#include <string>
#include <utility>
#include <vector>

#include "libcufetch/cufetch.hh"
#include "util/result.hpp"

// A module described as `description`, or a group if that's empty
static module_t make_module(const std::string& name, const std::string& description, std::vector<module_t> subs = {})
{
    module_t module{
        .name = name, .description = description, .example = "", .submodules = std::move(subs), .handler = nullptr
    };
    if (!description.empty())
        module.handler = [](const callback_info_t*) -> Result<std::string> { return Ok(""); };
    return module;
}

// The description of the module at `path`
static std::string find(const ModuleRegistry& registry, const std::string& path)
{
    const module_t* module = registry.Find(path);
    return module ? module->description : "none";
}

TEST_CASE("Modules are found by their full path", "[registry]")
{
    ModuleRegistry registry;
    registry.Register(make_module("a", "", { make_module("b", "nested", { make_module("c", "deeper") }) }));
    registry.Register(make_module("x.y.z", "dotted"));

    CHECK(find(registry, "a.b") == "nested");
    CHECK(find(registry, "a.b.c") == "deeper");
    CHECK(find(registry, "x.y.z") == "dotted");

    // "a" is a group
    for (const std::string path : { "", "a", "b", "a.", "a.b.c.d", "x", "x.y" })
        CHECK(find(registry, path) == "none");
}

TEST_CASE("A taken name stays with its first module", "[registry]")
{
    ModuleRegistry registry;
    registry.Register(make_module("os.name", "first"));
    registry.Register(make_module("os", "", { make_module("name", "second"), make_module("mine", "second") }));

    CHECK(find(registry, "os.name") == "first");
    CHECK(find(registry, "os.mine") == "second");
}

TEST_CASE("A group doesn't take its name", "[registry]")
{
    // Too long for the string's own buffer, so the registry's key views the heap
    const std::string group = "a.group.with.a.long.name";

    ModuleRegistry registry;
    registry.Register(make_module(group, "", { make_module("sub", "first") }));
    registry.Register(make_module(group, "second"));
    registry.Register(make_module(group, ""));

    CHECK(find(registry, group) == "second");
    CHECK(find(registry, group + ".sub") == "first");
    CHECK(registry.GetModules().size() == 2);
}

TEST_CASE("Modules are listed once, in the order they were registered", "[registry]")
{
    ModuleRegistry registry;
    registry.Register(make_module("b", "", { make_module("y", "1"), make_module("x", "2") }));
    registry.Register(make_module("a", "3"));
    registry.Register(make_module("b.x", "4"));

    std::string names;
    for (const module_t& module : registry.GetModules())
        names += module.name + ' ';
    CHECK(names == "b b.y b.x a ");
}
