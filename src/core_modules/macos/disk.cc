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

#include <sys/mount.h>
#include <sys/param.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "config.hpp"
#include "core_modules.hh"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "libcufetch/parse.hh"
#include "util/context.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

static std::string format_auto_query_string(std::string str, const struct statfs* fs)
{
    replace_str(str, "%1", fs->f_mntonname);
    replace_str(str, "%2", fs->f_mntfromname);
    replace_str(str, "%3", fs->f_fstypename);

    replace_str(str, "%4", fmt::format("$<disk({}).total>", fs->f_mntonname));
    replace_str(str, "%5", fmt::format("$<disk({}).free>", fs->f_mntonname));
    replace_str(str, "%6", fmt::format("$<disk({}).used>", fs->f_mntonname));
    replace_str(str, "%7", fmt::format("$<disk({}).used.perc>", fs->f_mntonname));
    replace_str(str, "%8", fmt::format("$<disk({}).free.perc>", fs->f_mntonname));

    return str;
}

static GeneralContext<DiskType> get_disk_type(const int flags)
{
    GeneralContext<DiskType> types;
    if (flags & MNT_DONTBROWSE)
        types.Set(DiskType::Hidden);
    else if (flags & MNT_REMOVABLE || !(flags & MNT_LOCAL))
        types.Set(DiskType::External);
    else
        types.Set(DiskType::Regular);

    if (flags & MNT_RDONLY)
        types.Set(DiskType::ReadOnly);

    return types;
}

static Result<> get_disk_info(const callback_info_t* callback_info, struct statfs* fs)
{
    if (callback_info->module_args[0].name != "disk" || callback_info->module_args[0].value.empty())
        return Err("no path or device to query, as in $<disk(/)>");

    const std::string& path = callback_info->module_args[0].value;
    if (statfs(path.c_str(), fs) != 0)
        return Err("statfs() failed on {}", path);
    return Ok();
}

MODFUNC(disk_fsname)
{
    struct statfs fs;
    TRY(get_disk_info(cb_info, &fs));

    return Ok(fs.f_fstypename);
}

MODFUNC(disk_device)
{
    struct statfs fs;
    TRY(get_disk_info(cb_info, &fs));

    return Ok(fs.f_mntfromname);
}

MODFUNC(disk_mountdir)
{
    struct statfs fs;
    TRY(get_disk_info(cb_info, &fs));

    return Ok(fs.f_mntonname);
}

MODFUNC(auto_disk)
{
    const int size = getfsstat(NULL, 0, MNT_WAIT);
    if (size <= 0)
        return Err("getfsstat() failed");

    struct statfs* buf = reinterpret_cast<struct statfs*>(malloc(sizeof(*buf) * (unsigned)size));
    if (getfsstat(buf, (int)(sizeof(*buf) * (unsigned)size), MNT_NOWAIT) <= 0)
    {
        free(buf);
        return Err("getfsstat() failed");
    }

    eval_state_t&                                      state     = cb_info->state;
    const bool                                         hide_line = state.line.hidden;
    bool                                               any_disk  = false;
    std::vector<std::pair<std::int32_t, std::int32_t>> shown;
    for (struct statfs* fs = buf; fs < buf + size; ++fs)
    {
        if (strcmp(fs->f_mntonname, "/") != 0 && strncmp(fs->f_mntfromname, "/dev", "/dev"_len) != 0 &&
            strcmp(fs->f_fstypename, "zfs") != 0 && strcmp(fs->f_fstypename, "fusefs.sshfs") != 0)
            continue;

        if (!g_config->auto_disks_types.Intersects(get_disk_type(fs->f_flags)))
            continue;

        if (!g_config->auto_disks_show_dupl)
        {
            const std::pair fsid{ fs->f_fsid.val[0], fs->f_fsid.val[1] };
            if (std::ranges::find(shown, fsid) != shown.end())
                continue;
            shown.push_back(fsid);
        }

        debug("AUTO: fs->f_mntonname = {} && fs->f_fstypename = {}", fs->f_mntonname, fs->f_fstypename);
        any_disk          = true;
        state.line.hidden = false;
        std::string line  = parse(format_auto_query_string(g_config->auto_disks_fmt, fs), state);
        // a failed module drops only its own disk
        if (!state.line.hidden)
            state.line.extra_lines.push_back(std::move(line));
    }
    // the disks replace the line, so it goes if they all failed
    state.line.hidden = hide_line || (any_disk && state.line.extra_lines.empty());

    free(buf);
    return Ok("");
}

MODFUNC(disk_types)
{
    struct statfs fs;
    TRY(get_disk_info(cb_info, &fs));

    const GeneralContext<DiskType> types = get_disk_type(fs.f_flags);
    std::string                    str;
    if (types.Has(DiskType::External))
        str += "External, ";
    if (types.Has(DiskType::Hidden))
        str += "Hidden, ";
    if (types.Has(DiskType::ReadOnly))
        str += "Read-only, ";

    if (!str.empty())
        str.erase(str.length() - 2);

    return Ok(str);
}

MODFUNC2(double, disk_total)
{
    struct statfs fs;
    TRY(get_disk_info(cb_info, &fs));

    return Ok(static_cast<double>(fs.f_blocks * fs.f_bsize));
}

MODFUNC2(double, disk_free)
{
    struct statfs fs;
    TRY(get_disk_info(cb_info, &fs));

    return Ok(static_cast<double>(fs.f_bfree * fs.f_bsize));
}

MODFUNC2(double, disk_avail)
{
    struct statfs fs;
    TRY(get_disk_info(cb_info, &fs));

    // Unlike f_bfree, without the blocks reserved for root
    return Ok(static_cast<double>(fs.f_bavail * fs.f_bsize));
}

MODFUNC2(double, disk_used)
{
    return Ok(TRY_GET(disk_total(cb_info)) - TRY_GET(disk_free(cb_info)));
}
