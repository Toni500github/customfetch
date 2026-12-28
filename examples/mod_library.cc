/* This is an example for a plugin you could install in ~/.config/customfetch/plugins/

Plugins are essentially custom(fetch) libraries where you can create modules that you can implement yourself and register using libcufetch!
They have to be compiled as shared libraries **with no name mangling!!**, with one start() and finish() functions. Scroll down for more details on both functions.

To compile this from the source tree, run `g++ -std=c++20 -I../include -I../include/libs -shared -fPIC mod_library.cc -o mod_library.so`.
With customfetch installed, `-I/usr/include/libcufetch` replaces both -I flags.
*/

#include <cstdlib>
#include <libcufetch/common.hh>
#include <libcufetch/cufetch.hh>
#include <string>

// The config. Its header isn't installed, so plugins only get a reference to it.
class TomlAPI;

/* The handler that we'll use for our module. Handlers take as input the `const callback_info_t*` struct
 * and return a `Result` of the value to show, which can also be a number (`Result<int>`, `Result<double>`...).
 * Return `Err("why")` instead to drop the whole layout line.
 */
Result<std::string> test_func(const callback_info_t* _)
{
    return Ok("Hello!");
}

const char* g_useless_malloc;

/* Start function.

The start function takes in a handle, This handle is going to be the plugin library itself, as returned by dlopen().
And also take the config, loaded from customfetch.

It gets called once we have loaded the plugin shared library.

*/
APICALL EXPORT PLUGIN_INIT(void* handle, const TomlAPI& config)
{
    /* Our goal in this example is to create a `modification.test` module, This will just return "Hello!" and nothing else. */
    /* The way we'll do this is we will create the test module, with no submodules and a handler (that just returns "Hello!"). */
    /* But then we will also create the modification module, which won't do anything other than hold the test module as a submodule. */
    /* We will then register the modification module. We won't register the test module because it is already a submodule and will be implicitly added. */

    /* Here we create the 'test' submodule. in customfetch there's no practical difference between a parent module and a submodule. So we just define it like any other module. */
    /* We will not register this, it will be implicitly added through its parent module (so we can't directly invoke `test`, we can only invoke `modification.test`) */
    module_t test_module = { "test", "a generic submodule description", "Hello!", {}, test_func };

    /* And here we create the 'modification' module. This is what we're actually going to register and it will include the test module as a submodule. */
    /* This module doesn't have a handler, so it can't be used in the config (`modification` prints "(unknown/invalid module)"). We'll instead use `modification.test` in the config (which does have a handler). */
    module_t modification_module = {
        "modification", "root module description", "", { std::move(test_module) }, nullptr
    };

    /* Register the module. */
    /* This will take the modification module, recursively add it and its submodules to the list, and continue until its finished everything. */
    /* Registering { "modification.test", ..., {}, test_func } alone would do the same. */
    cf_register_module(modification_module);

    /* Lookup the finish function on why this */
    g_useless_malloc = reinterpret_cast<const char*>(malloc(16));

    /* And done, after this customfetch will call our handler whenever our test module is invoked in the layout. */
}

/* Finish function.
 *
 * The finish function gets called when customfetch exits, with the same handle as start().
 * You should put free here any thing you have manually allocated to avoid memory leaks.
 */
APICALL EXPORT PLUGIN_FINISH(void* handle)
{
    std::free((void*)g_useless_malloc);
}
