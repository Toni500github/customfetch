#include "libcufetch/cufetch.hh"

#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "config.hpp"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "registry.hpp"

std::unique_ptr<Config> g_config;
ModuleRegistry          g_registry;

#if DEBUG
bool g_debug_print = true;
#else
bool g_debug_print = false;
#endif

void ModuleRegistry::Register(module_t module)
{
    std::vector<module_t> submodules = std::move(module.submodules);

    auto it = m_paths.find(module.name);
    if (it == m_paths.end())
    {
        module_t& added = m_modules.emplace_back(std::move(module));
        it              = m_paths.emplace(added.name, &added).first;
    }
    else if (module.handler && it->second->handler)
    {
        warn("the module '{}' is already registered, ignoring the new one", module.name);
    }
    else if (module.handler)
    {
        // Not the name, which the key views
        module_t& group   = *it->second;
        group.description = std::move(module.description);
        group.example     = std::move(module.example);
        group.handler     = std::move(module.handler);
    }

    const std::string_view path = it->first;
    for (module_t& submodule : submodules)
    {
        submodule.name = fmt::format("{}.{}", path, submodule.name);
        Register(std::move(submodule));
    }
}

const module_t* ModuleRegistry::Find(const std::string_view path) const
{
    const auto it = m_paths.find(path);
    return it != m_paths.end() && it->second->handler ? it->second : nullptr;
}

/* Register a module, and its submodules, to customfetch. */
APICALL EXPORT void cf_register_module(const module_t& module)
{
    g_registry.Register(module);
}
