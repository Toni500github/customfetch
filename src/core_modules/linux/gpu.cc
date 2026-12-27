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

static Result<std::string> get_gpu_syspath(const callback_info_t* cb_info)
{
    // $<gpu1>: the card number after "gpu"
    const std::string_view id = (cb_info && cb_info->module_args[0].name.length() > 3)
                                    ? std::string_view(cb_info->module_args[0].name).substr(3)
                                    : "0";

    const std::optional<std::uint16_t> id_num = str_to_num<std::uint16_t>(id);
    if (!id_num)
        return Err("'{}' isn't a GPU number", id);
    std::uint16_t id_iter = *id_num;

    const std::uint16_t max_iter = 10;
    std::string         sys_path;
    for (std::uint16_t i = 0; i <= max_iter; i++)
    {
        sys_path = "/sys/class/drm/card" + fmt::to_string(id_iter);
        if (fs::exists(sys_path + "/device/device") && fs::exists(sys_path + "/device/vendor"))
            return Ok(sys_path);
        else
            id_iter++;
    }

    return Err("no GPU with a PCI vendor and device in /sys/class/drm/");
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

    debug("GPU name = {}", *name);
    if (*name == UNKNOWN)
        return Err("PCI device {}:{} isn't in pci.ids", vendor, device);

    // "TU117 [GeForce GTX 1650]" -> "GeForce GTX 1650"
    const size_t bracket_open_pos  = name->find('[');
    const size_t bracket_close_pos = name->find(']');
    if (bracket_open_pos != std::string::npos && bracket_close_pos != std::string::npos)
        return Ok(name->substr(bracket_open_pos + 1, bracket_close_pos - bracket_open_pos - 1));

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
