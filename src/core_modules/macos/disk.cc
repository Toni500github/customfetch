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

#include "platform.hpp"
#if CF_MACOS

#  include <sys/mount.h>
#  include <sys/param.h>
#  include <sys/types.h>

#  include <cstring>
#  include <string>

#  include "config.hpp"
#  include "core_modules.hh"
#  include "fmt/format.h"
#  include "i18n.hpp"
#  include "libcufetch/common.hh"
#  include "switch_fnv1a.hpp"
#  include "util/strings.hpp"

static std::string format_auto_query_string(std::string str, const struct statfs* fs)
{
    replace_str(str, "%1", fs->f_mntonname);
    replace_str(str, "%2", fs->f_mntfromname);
    replace_str(str, "%3", fs->f_fstypename);

    replace_str(str, "%4", fmt::format("$<disk({}).total>", fs->f_mntonname));
    replace_str(str, "%5", fmt::format("$<disk({}).free>", fs->f_mntonname));
    replace_str(str, "%6", fmt::format("$<disk({}).used>", fs->f_mntonname));
    replace_str(str, "%7", fmt::format("$<disk({}).used_perc>", fs->f_mntonname));
    replace_str(str, "%8", fmt::format("$<disk({}).free_perc>", fs->f_mntonname));

    return str;
}

static int get_disk_type(const int flags)
{
    int type = 0;
    if (flags & MNT_DONTBROWSE)
        type = DISK_VOLUME_TYPE_HIDDEN;
    else if (flags & MNT_REMOVABLE || !(flags & MNT_LOCAL))
        type = DISK_VOLUME_TYPE_EXTERNAL;
    else
        type = DISK_VOLUME_TYPE_REGULAR;

    if (flags & MNT_RDONLY)
        type |= DISK_VOLUME_TYPE_READ_ONLY;

    return type;
}

static bool get_disk_info(const callback_info_t* callback_info, struct statfs* fs)
{
    if (callback_info->module_args->name != "disk" ||
        (callback_info->module_args->name == "disk" && callback_info->module_args->value.empty()))
        die("Module disk doesn't have an argmument to the path/device to query");

    const std::string& path = callback_info->module_args->value;
    return (statfs(path.c_str(), fs) == 0);
}

MODFUNC(disk_fsname)
{
    struct statfs fs;
    if (!get_disk_info(cb_info, &fs))
        return Err("statfs() failed on {}", cb_info->module_args->value);

    return Ok(fs.f_fstypename);
}

MODFUNC(disk_device)
{
    struct statfs fs;
    if (!get_disk_info(cb_info, &fs))
        return Err("statfs() failed on {}", cb_info->module_args->value);

    return Ok(fs.f_mntfromname);
}

MODFUNC(disk_mountdir)
{
    struct statfs fs;
    if (!get_disk_info(cb_info, &fs))
        return Err("statfs() failed on {}", cb_info->module_args->value);

    return Ok(fs.f_mntonname);
}

MODFUNC(auto_disk)
{
    const std::string& auto_disks_fmt =
        g_config->GetValue<std::string>("auto.disk.fmt", "${auto}Disk (%1): $<disk(%1)>", true);

    static int auto_disks_types = 0;
    if (auto_disks_types == 0)
    {
        for (const std::string& str :
             g_config->GetValueArrayStr("auto.disk.display-types", { "external", "regular", "read-only" }))
        {
            switch (fnv1a32::hash(str))
            {
                case "removable"_fnv1a32:  // deprecated
                case "external"_fnv1a32:   auto_disks_types |= DISK_VOLUME_TYPE_EXTERNAL; break;
                case "regular"_fnv1a32:    auto_disks_types |= DISK_VOLUME_TYPE_REGULAR; break;
                case "read-only"_fnv1a32:  auto_disks_types |= DISK_VOLUME_TYPE_READ_ONLY; break;
                case "hidden"_fnv1a32:     auto_disks_types |= DISK_VOLUME_TYPE_HIDDEN; break;
            }
        }
    }

    const int size = getfsstat(NULL, 0, MNT_WAIT);
    if (size <= 0)
        die(_("Failed to get Disk infos"));

    struct statfs* buf = reinterpret_cast<struct statfs*>(malloc(sizeof(*buf) * (unsigned)size));
    if (getfsstat(buf, (int)(sizeof(*buf) * (unsigned)size), MNT_NOWAIT) <= 0)
        die(_("Failed to get Disk infos"));

    parse_args_t& parse_args = cb_info->parse_args;
    const bool    hide_line  = parse_args.hide_line;
    bool          any_disk   = false;
    for (struct statfs* fs = buf; fs < buf + size; ++fs)
    {
        if (strcmp(fs->f_mntonname, "/") != 0 && !has_start(fs->f_mntfromname, "/dev") &&
            strcmp(fs->f_fstypename, "zfs") != 0 && strcmp(fs->f_fstypename, "fusefs.sshfs") != 0)
            continue;

        if (!(auto_disks_types & get_disk_type(fs->f_flags)))
            continue;

        debug("AUTO: fs->f_mntonname = {} && fs->f_fstypename = {}", fs->f_mntonname, fs->f_fstypename);
        any_disk                 = true;
        parse_args.no_more_reset = false;
        parse_args.hide_line     = false;
        std::string line         = parse(format_auto_query_string(auto_disks_fmt, fs), parse_args);
        // a failed module drops only its own disk
        if (!parse_args.hide_line)
            parse_args.tmp_layout.push_back(std::move(line));
    }
    // the disks replace the line, so it goes if they all failed
    parse_args.hide_line = hide_line || (any_disk && parse_args.tmp_layout.empty());

    free(buf);
    return Ok("");
}

MODFUNC(disk_types)
{
    struct statfs fs;
    if (!get_disk_info(cb_info, &fs))
        return Err("statfs() failed on {}", cb_info->module_args->value);

    const int   types = get_disk_type(fs.f_flags);
    std::string str;
    if (types & DISK_VOLUME_TYPE_EXTERNAL)
        str += "External, ";
    if (types & DISK_VOLUME_TYPE_HIDDEN)
        str += "Hidden, ";
    if (types & DISK_VOLUME_TYPE_READ_ONLY)
        str += "Read-only, ";

    if (!str.empty())
        str.erase(str.length() - 2);

    return Ok(str);
}

MODFUNC2(double, disk_total)
{
    struct statfs fs;
    if (!get_disk_info(cb_info, &fs))
        return Err("statfs() failed on {}", cb_info->module_args->value);

    return Ok(static_cast<double>(fs.f_blocks * fs.f_bsize));
}

MODFUNC2(double, disk_free)
{
    struct statfs fs;
    if (!get_disk_info(cb_info, &fs))
        return Err("statfs() failed on {}", cb_info->module_args->value);

    return Ok(static_cast<double>(fs.f_bfree * fs.f_bsize));
}

MODFUNC2(double, disk_used)
{
    return Ok(TRY_GET(disk_total(cb_info)) - TRY_GET(disk_free(cb_info)));
}

#endif
