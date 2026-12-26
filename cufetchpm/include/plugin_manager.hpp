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

#ifndef _PLUGIN_MANAGER_HPP_
#define _PLUGIN_MANAGER_HPP_

// Installing, updating and removing plugin repositories

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "manifest.hpp"
#include "state_manager.hpp"
#include "util/paths.hpp"

// ------------------------------
// Globals
// ------------------------------

// The command line options of the cufetchpm subcommand
inline struct operations_t
{
    // install -f: reinstall repositories and replace libraries that already exist
    bool install_force = false;

    // install --yes: don't ask anything
    bool install_shut_up = false;

    // list -v: show every plugin's details
    bool list_verbose = false;

    // The subcommand's arguments: repositories, paths or plugin names
    std::vector<std::string> arguments;
} g_options;

// ------------------------------
// Classes
// ------------------------------

// Builds plugin repositories and installs their libraries. Errors die
class PluginManager
{
public:
    /**
     * @param state_manager The installed repositories, updated as repositories are installed and removed
     * @param config_path <config>/plugins, where each repository's libraries go
     * @param cache_path Where repositories are cloned and kept for updates
     **/
    PluginManager(StateManager&& state_manager, fs::path config_path, fs::path cache_path)
        : m_state_manager(std::move(state_manager)),
          m_config_path(std::move(config_path)),
          m_cache_path(std::move(cache_path))
    {}

    /**
     * Clone a repository into a temporary cache directory, then BuildPlugins() it
     * @param repo The git URL
     **/
    void AddPluginsRepo(const std::string& repo);

    /**
     * Build the plugins of a repository, move it to the cache as <cache>/cufetchpm/<name>,
     * and move the built libraries to <config>/plugins/<name>/
     * @param working_dir The repository, with a cufetchpm.toml. It's moved, not copied
     **/
    void BuildPlugins(const fs::path& working_dir);

    // Pull every installed repository and rebuild the ones whose git hash changed
    void UpdateRepos();

    /**
     * Check if a plugin uses a module prefix of an installed plugin
     * @param plugin The plugin to install
     **/
    bool IsPluginConflicting(const plugin_t& plugin);

    /**
     * Remove a repository's cache, libraries and state
     * @param repo_name The repository name
     **/
    void RemoveRepo(const std::string& repo_name);

private:
    StateManager m_state_manager;

    // <config>/plugins, where each repository's libraries go
    fs::path m_config_path;

    // Where repositories are cloned and kept for updates
    fs::path m_cache_path;
};

#endif  // _PLUGIN_MANAGER_HPP_
