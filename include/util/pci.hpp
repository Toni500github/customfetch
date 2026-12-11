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

#ifndef _UTIL_PCI_HPP_
#define _UTIL_PCI_HPP_

// PCI vendor and device names, from the table in pci.ids.hpp

#include <cstddef>
#include <string>
#include <string_view>

#include "libcufetch/common.hh"

/**
 * Get the name of a device, with a binary search of the vendor in the PCI table
 * @param vendor_id_s The vendor ID, with or without "0x" (e.g. 10de)
 * @param pci_id_s The device ID, with or without "0x" (e.g. 1f82)
 * @return The device name, else UNKNOWN
 **/
EXPORT std::string bs_pci_array(const std::string_view vendor_id_s, const std::string_view pci_id_s);

/**
 * Get the name of a vendor, with a binary search in the PCI table
 * @param vendor_id_s The vendor ID, with or without "0x" (e.g. 10de)
 * @return The vendor name, else UNKNOWN
 **/
EXPORT std::string bs_pci_array(const std::string_view vendor_id_s);

/**
 * Get the device name at a position of `all_ids`. A name in brackets is preferred
 * @param dev_entry_pos Where the device's line starts
 **/
EXPORT std::string name_from_entry(size_t dev_entry_pos);

/**
 * Get the vendor name at a position of `all_ids`
 * @param vendor_entry_pos Where the vendor's line starts
 * @param vendor_id_s The vendor ID (e.g. 10de)
 * @return The vendor name, else UNKNOWN
 **/
EXPORT std::string vendor_from_entry(const size_t vendor_entry_pos, const std::string_view vendor_id_s);

#endif  // _UTIL_PCI_HPP_
