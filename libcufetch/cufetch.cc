#include "libcufetch/cufetch.hh"

#include <memory>

#include "config.hpp"

std::unique_ptr<Config> g_config;

#if DEBUG
bool g_debug_print = true;
#else
bool g_debug_print = false;
#endif

static std::vector<module_t> g_modules;

static void add_module(const module_t& module, const std::string& prefix = "")
{
    g_modules.emplace_back(module).name = prefix + module.name;

    for (const module_t& submodule : module.submodules)
        add_module(submodule, prefix + module.name + ".");
}

/* Register a module, and its submodules, to customfetch. */
APICALL EXPORT void cf_register_module(const module_t& module)
{
    add_module(module);
}

/* Get a list of all modules registered. */
APICALL EXPORT const std::vector<module_t>& cf_get_modules()
{
    return g_modules;
}
