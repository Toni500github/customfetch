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

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "config.hpp"
#include "core_modules.hh"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/pci.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

// The folder of the GPU given by number, from 0: $<gpu(1)> is the second one with a PCI ID
static Result<std::string> get_gpu_syspath(const callback_info_t* cb_info)
{
    const std::string&                 arg    = cb_info->module_args[0].value;
    const std::optional<std::uint16_t> number = str_to_num<std::uint16_t>(arg.empty() ? "0" : arg);
    if (!number)
        return Err("'{}' isn't a GPU number, as in $<gpu(1)>", arg);

    // Not the number in cardN, which can start from 1 and have gaps
    std::uint16_t found = 0;
    for (int i = 0; i < 64; i++)
    {
        const std::string& sys_path = fmt::format("/sys/class/drm/card{}", i);
        if (fs::exists(sys_path + "/device/device") && fs::exists(sys_path + "/device/vendor") && found++ == *number)
            return Ok(sys_path);
    }

    return Err("no GPU {} with a PCI vendor and device in /sys/class/drm/", *number);
}

MODFUNC(gpu_name)
{
    const std::string& sys_path = TRY_GET(get_gpu_syspath(cb_info));

    const std::string& vendor = read_by_syspath((sys_path + "/device/vendor").c_str());
    const std::string& device = read_by_syspath((sys_path + "/device/device").c_str());
    if (vendor == UNKNOWN || device == UNKNOWN)
        return Err("{}/device/vendor or device couldn't be read", sys_path);

    std::optional<std::string> name;
    if (vendor == "0x1002")
        name = search_amdgpu_ids(
            g_config->amdgpu_ids_files, device, read_by_syspath((sys_path + "/device/revision").c_str()));
    if (!name)
        name = search_pci_ids(g_config->pci_ids_files, vendor, device);
    if (!name)
        name = bs_pci_array(vendor, device);

    debug("name of the PCI device {}:{} = '{}'", vendor, device, *name);
    if (*name == UNKNOWN)
        return Err("PCI device {}:{} isn't in pci.ids", vendor, device);

    return Ok(*name);
}

MODFUNC(gpu_vendor)
{
    const std::string& sys_path = TRY_GET(get_gpu_syspath(cb_info));

    const std::string& vendor_id = read_by_syspath((sys_path + "/device/vendor").c_str());
    if (vendor_id == UNKNOWN)
        return Err("{}/device/vendor couldn't be read", sys_path);

    // Vendors rarely change, and searching the files is slower than the table
    std::string vendor = bs_pci_array(vendor_id);
    if (vendor == UNKNOWN)
        vendor = search_pci_ids(g_config->pci_ids_files, vendor_id).value_or(UNKNOWN);
    if (vendor == UNKNOWN)
        return Err("PCI vendor {} isn't in pci.ids", vendor_id);

    return Ok(vendor);
}
