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

#include "util/pci.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include "pci.ids.hpp"
#include "util/strings.hpp"

std::string bs_pci_array(const std::string_view vendor_id_s, const std::string_view pci_id_s)
{
    const std::string_view vendor_id = vendor_id_s.starts_with("0x") ? vendor_id_s.substr(2) : vendor_id_s;
    const std::string_view pci_id    = pci_id_s.starts_with("0x") ? pci_id_s.substr(2) : pci_id_s;

    size_t left = 0, right = pci_vendors_array.size(), mid;

    while (right >= left)
    {
        mid = left + (right - left) / 2;

        // If the element is present at the middle
        // itself
        if (pci_vendors_array.at(mid) == vendor_id)
            break;

        // If element is smaller than mid, then
        // it can only be present in left subarray
        if (pci_vendors_array.at(mid) > vendor_id)
            right = mid - 1;

        // Else the element can only be present
        // in right subarray
        if (pci_vendors_array.at(mid) < vendor_id)
            left = mid + 1;
    }

    size_t approx_vendors_location = pci_vendors_location_array.at(mid);
    size_t vendor_location         = all_ids.find(vendor_id, approx_vendors_location);
    size_t device_location         = all_ids.find(pci_id, vendor_location);

    if (vendor_location == std::string::npos || device_location == std::string::npos)
        return UNKNOWN;

    // Here we use find from vendors_location because as it turns out, lower_bound doesn't return WHERE it is, but where
    // "val" can be placed without affecting the order of the string (binary search stuff) so we have to find from the
    // point onwards to find the actual line, it is still a shortcut, better than searching from 0.
    return name_from_entry(device_location);
}

std::string bs_pci_array(const std::string_view vendor_id_s)
{
    const std::string_view vendor_id = vendor_id_s.starts_with("0x") ? vendor_id_s.substr(2) : vendor_id_s;

    size_t left = 0, right = pci_vendors_array.size(), mid;

    while (right >= left)
    {
        mid = left + (right - left) / 2;

        // If the element is present at the middle
        // itself
        if (pci_vendors_array.at(mid) == vendor_id)
            break;

        // If element is smaller than mid, then
        // it can only be present in left subarray
        if (pci_vendors_array.at(mid) > vendor_id)
            right = mid - 1;

        // Else the element can only be present
        // in right subarray
        if (pci_vendors_array.at(mid) < vendor_id)
            left = mid + 1;
    }

    const size_t approximate_vendors_location = pci_vendors_location_array.at(mid);
    const size_t vendors_location             = all_ids.find(vendor_id, approximate_vendors_location);

    if (vendors_location == std::string::npos)
        return UNKNOWN;

    // Here we use find from vendors_location because as it turns out, lower_bound doesn't return WHERE it is, but where
    // "val" can be placed without affecting the order of the string (binary search stuff) so we have to find from the
    // point onwards to find the actual line, it is still a shortcut, better than searching from 0.
    return vendor_from_entry(vendors_location, vendor_id);
}

std::string name_from_entry(size_t dev_entry_pos)
{
    dev_entry_pos += 6;  // Offset from the first character to the actual name that we want (xxxx  <device name>)

    std::string name = std::string(all_ids.substr(dev_entry_pos, all_ids.find('\n', dev_entry_pos) - dev_entry_pos));

    const size_t bracket_open_pos  = name.find('[');
    const size_t bracket_close_pos = name.find(']');
    if (bracket_open_pos != std::string::npos && bracket_close_pos != std::string::npos)
        name = name.substr(bracket_open_pos + 1, bracket_close_pos - bracket_open_pos - 1);

    return name;
}

std::string vendor_from_entry(const size_t vendor_entry_pos, const std::string_view vendor_id_s)
{
    size_t end_line_pos = all_ids.find('\n', vendor_entry_pos);
    if (end_line_pos == std::string::npos)
        end_line_pos = all_ids.length();  // If no newline is found, set to end of string

    const std::string& line = std::string(all_ids.substr(vendor_entry_pos, end_line_pos - vendor_entry_pos));

    const size_t       after_id_pos = line.find(vendor_id_s) + 4;
    const std::string& description  = line.substr(after_id_pos);

    const size_t first = description.find_first_not_of(' ');
    if (first == std::string::npos)
        return UNKNOWN;

    const size_t last = description.find_last_not_of(' ');

    return description.substr(first, (last - first + 1));
}
