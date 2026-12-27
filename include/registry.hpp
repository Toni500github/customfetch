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

#ifndef _REGISTRY_HPP_
#define _REGISTRY_HPP_

// The registered modules, which aren't part of the plugin API. Plugins only add theirs with cf_register_module()

#include <list>
#include <string_view>
#include <unordered_map>

#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"

// ------------------------------
// Classes
// ------------------------------

// Every module the tags can query, by its full dotted name
class EXPORT ModuleRegistry
{
public:
    ModuleRegistry() = default;

    // m_paths points into m_modules
    ModuleRegistry(const ModuleRegistry&)            = delete;
    ModuleRegistry& operator=(const ModuleRegistry&) = delete;

    /**
     * Add a module and its submodules. A name that has a module keeps it, and another one is skipped with a warning.
     * A group (a module without a handler) doesn't take its name, so a module can still get it. The submodules are
     * added in any case
     * @param module The module, whose name can be a dotted path
     **/
    void Register(module_t module);

    /**
     * Look up a module that can be queried
     * @param path Its full dotted name, e.g. "cpu.freq.max"
     * @return The module, or null if there's none or it's only a group
     **/
    [[nodiscard]] const module_t* Find(std::string_view path) const;

    // Every module and group in the order they were registered, with its full dotted name and no submodules
    [[nodiscard]] const std::list<module_t>& GetModules() const { return m_modules; }

private:
    // A list, so adding a module doesn't move the others
    std::list<module_t> m_modules;

    // The keys view the modules' names
    std::unordered_map<std::string_view, module_t*> m_paths;
};

// ------------------------------
// Globals
// ------------------------------

// Where cf_register_module() adds the modules. Defined in libcufetch.so
EXPORT extern ModuleRegistry g_registry;

#endif  // _REGISTRY_HPP_
