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

#include <sys/utsname.h>

#include <filesystem>
#include <string>
#include <string_view>

#include "core_modules.hh"
#include "libcufetch/common.hh"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/strings.hpp"

#define DMI_PATH "/sys/devices/virtual/dmi/id/"

MODFUNC(host)
{
    std::string name = read_by_syspath(DMI_PATH "board_name");
    std::string version, vendor;
    if (name != UNKNOWN)
    {
        version = read_by_syspath(DMI_PATH "board_version");
        vendor  = read_by_syspath(DMI_PATH "board_vendor");
        if (vendor == "Micro-Star International Co., Ltd.")
            vendor = "MSI";
    }
    else if (name = read_by_syspath(DMI_PATH "product_name"); name != UNKNOWN)
    {
        version = read_by_syspath(DMI_PATH "product_version");

        // everyone does it like "KVM/QEMU Standard PC (...) (host_version)" so why not
        if (name.starts_with("Standard PC"))
        {
            vendor = "KVM/QEMU";
            if (version != UNKNOWN)
                version = '(' + version + ')';
        }
    }
    else
    {
        return Err("no board or product name in " DMI_PATH);
    }

    std::string ret = (vendor.empty() || vendor == UNKNOWN) ? name : vendor + ' ' + name;
    if (version != UNKNOWN)
        ret += ' ' + version;
    return Ok(ret);
}

MODFUNC(host_name)
{
    std::string name = read_by_syspath(DMI_PATH "board_name");
    if (name == UNKNOWN)
        name = read_by_syspath(DMI_PATH "product_name");
    if (name == UNKNOWN)
        return Err("no board or product name in " DMI_PATH);

    return Ok(name);
}

MODFUNC(host_version)
{
    const std::string& version = fs::exists(DMI_PATH "board_name") ? read_by_syspath(DMI_PATH "board_version")
                                                                   : read_by_syspath(DMI_PATH "product_version");
    if (version == UNKNOWN)
        return Err("no board or product version in " DMI_PATH);

    return Ok(version);
}

MODFUNC(host_vendor)
{
    if (fs::exists(DMI_PATH "board_name"))
    {
        const std::string& vendor = read_by_syspath(DMI_PATH "board_vendor");
        if (vendor == UNKNOWN)
            return Err("no board vendor in " DMI_PATH);
        return Ok(vendor);
    }

    if (read_by_syspath(DMI_PATH "product_name").starts_with("Standard PC"))
        return Ok("KVM/QEMU");

    return Err("no board or product vendor in " DMI_PATH);
}

MODFUNC(arch)
{
    return Ok(g_core_state.uname.machine);
}
