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

#ifndef _UTIL_SHARED_OBJECT_HPP_
#define _UTIL_SHARED_OBJECT_HPP_

// Loading shared libraries at runtime

#include <dlfcn.h>

#include "platform.hpp"

/**
 * Load a shared library, resolving every symbol now
 * @param lib The library's file name or path
 * @return The handle, or NULL (see dlerror())
 **/
#define LOAD_LIBRARY(lib) dlopen(lib, RTLD_NOW);

/**
 * Declare `func` as a pointer to the function of the same name in a loaded library
 * @param handler The library handle, from LOAD_LIBRARY()
 * @param ret_type What the function returns
 * @param func The function name
 * @param ... The function's parameter types, if any
 **/
#define LOAD_LIB_SYMBOL(handler, ret_type, func, ...) \
    typedef ret_type (*func##_t)(__VA_ARGS__);        \
    func##_t func = reinterpret_cast<func##_t>(dlsym(handler, #func));

/**
 * Unload a library loaded with LOAD_LIBRARY()
 * @param handle The library handle
 **/
#define UNLOAD_LIBRARY(handle) dlclose(handle);

// Plugins are shared libraries with this extension
#if CF_WINDOWS
constexpr char LIBRARY_EXTENSION[] = ".dll";
#elif CF_MACOS
constexpr char LIBRARY_EXTENSION[] = ".dylib";
#else
constexpr char LIBRARY_EXTENSION[] = ".so";
#endif

#endif  // _UTIL_SHARED_OBJECT_HPP_
