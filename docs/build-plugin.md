# Developing a Customfetch Plugin

> [!Note]
> This guide is a work in progress and may change as customfetch continues to develop.

Since version `v2.0.0-beta1`, **customfetch** has evolved beyond being just another neofetch-like program that displays system information.  
It now supports **user-made plugins**, allowing developers to fetch and display any type of information they want directly within customfetch.

This means you no longer need separate tools like [onefetch](https://github.com/o2sh/onefetch) (for Git information) or [githubfetch](https://github.com/isa-programmer/githubfetch) (for GitHub profile information).  
With customfetch, you can display as much and different fetched infos you'd like in one single config.

Developing a customfetch plugin requires **basic to intermediate C++ knowledge**, as also Git.

---

## What Are Customfetch Plugins?

Customfetch plugins are dynamically loaded modules that provide external info fetching, used in the module tag `$<>`.  
When the configuration is parsed, customfetch automatically calls the corresponding plugin function to fetch and display the data.

Currently, plugins can only extend **data fetching** capabilities — they cannot modify the overall appearance or behavior of customfetch itself.


## 1. Initializing Your Plugin Project

If you want your plugin to be installable through customfetch’s plugin manager, `cufetchpm`, start by setting up your repository and manifest.

1. **Create a new Git repository**

2. **Generate a template manifest file:**

```bash
$ cufetchpm gen-manifest
```
This command creates a `cufetchpm.toml` file with explanatory comments for each configuration option.
After doing that, modify the manifest template with your repository name and url and other changes if needed.

## 2. Developing the Plugin
Currently, plugins are only supported via the C++ API. Bindings for other languages like C, Rust, or Go are not yet available.

For this example, we will create a simple repository containing one plugin.  
If you want to see how to include multiple plugins in a single repository, refer to the [customfetch-plugin-github](https://github.com/Toni500github/customfetch-plugin-github/) example.

### Example Plugin Source

Create a new file called `test-plugin.cc` and include the required headers:

```c++
#include <libcufetch/common.hh>
#include <libcufetch/cufetch.hh>

class TomlAPI;
```

<details>
<summary><b>About the headers</b></summary>

* `<libcufetch/common.hh>` - includes logging utilities (`error`, `warn`, `info`, `debug`) and helpful macros such as `APICALL`, `EXPORT`, `PLUGIN_INIT`, and `PLUGIN_FINISH`.
* `<libcufetch/cufetch.hh>` - defines important structs like `module_arg_t`, `callback_info_t`, `module_t`, `module_value_t`, and the `cf_register_module()` function used for module registration. It also includes `<libcufetch/parse.hh>` (`parse()`, `eval_state_t`) and `Result`, `Ok` and `Err`.
* `TomlAPI` is the class of the customfetch config. Its header isn't installed, so it's only declared.
</details>

---

### Defining a Handler Function

A handler function takes a `const callback_info_t*` parameter and returns a `Result` of the value to show.  
Let’s create a simple submodule handler:

```c++
Result<std::string> test_submod_func(const callback_info_t* cb) {
    return Ok("Sub module");
}
```

The value doesn't have to be text, since customfetch turns it into text when it renders the line:

| Handler's return type | Example | Shown as |
|---|---|---|
| `Result<std::string>` | `Ok("Sub module")` | `Sub module` |
| `Result<int>`, or any other integer type | `Ok(12)` | `12` |
| `Result<double>` or `Result<float>` | `Ok(40.625)` | `40.62`, with the user's `decimals` |
| `Result<bool>` | `Ok(true)` | `true` |
| `Result<data_amount_t>` | `Ok(data_amount_t{ 1536 })` | `1.50 KiB`, in the user's `byte-units` and with their `decimals` |
| | `Ok(data_amount_t{ 1536, "kB" })` | `1.53600`, in the unit asked for |
| `Result<percentage_t>` | `Ok(percentage_t{ 5, 10 })` | `50.00%`, in the user's `percentage-colors` and with their `percentage-decimals` |

A handler that returns values of different types can return a `Result<module_value_t>`, which holds any of them.
For another format, such as a fixed number of decimals, return the text.

Return `Err("why it failed")` instead when there's nothing to show: customfetch then drops the whole layout line,
and prints the message with `--debug`.
<details>
<summary><b>About callback_info_t</b></summary>
  
  The struct `callback_info_t` contains:
  * `const std::vector<module_arg_t>& module_args`: the parts of the module path, each with its `name` and its `value`, the argument between the parentheses (empty without one). An argument may be specified for any part (e.g. `disk(/).used(GiB)`), so for `$<test.hi(a)>` `module_args.back().value` is `a`. Check the size before reading one by its index: an escaped dot (`$<test\\.hi>`) doesn't split the path, so there can be fewer parts than in the module's name
  * `eval_state_t& state`: the line the tag is in. Pass it to `parse()` to parse a string with tags (e.g. to color your
    output), or to `get_and_color_percentage()`. A tag that `parse()` can't parse or render fails the whole render,
    unlike your own `Err`.
      ```c++
      // The line a tag is evaluated in. Module handlers get it to parse more tags, color a percentage or add lines
      struct eval_state_t
      {
          // The render the line is part of
          render_context_t& ctx;

          // Where `hidden` and `extra_lines` go
          line_t& line;

          // What the line is part of
          LineKind kind;

          // Why a parse() or get_and_color_percentage() for this line failed, e.g. a malformed tag. It fails the render
          // once the handler returns
          std::string error{};
      };
      ```
    `ctx.no_colors` tells if colors are off (`--no-color`), and pushing strings to `line.extra_lines` replaces the
    line with them, as `auto.disk` does.
</details>

---

### Plugin Initialization Function

Next, define the plugin’s main initialization entry point.  
This function is automatically called when the plugin is successfully loaded.

```c++
APICALL EXPORT PLUGIN_INIT(void *handle, const TomlAPI& config) {
 
}

APICALL EXPORT PLUGIN_FINISH(void *handle) {

}
```
* `handle` — The plugin (shared library) handle, as returned by `dlopen()`.
* `config` — An instance of the parsed customfetch config file.

Inside this function, you will declare and register the modules your plugin provides.
`PLUGIN_FINISH` is called when customfetch exits, with the same handle, to free what the plugin allocated.

---

### Defining and Registering Modules

customfetch allows defining **nested modules** (submodules).  
For this reason, it’s best to define modules from the bottom up.

```c++
// Define a submodule. There’s no practical difference between a module and a submodule in customfetch.
// The fields are the name, the description and an example output, both shown by `customfetch -l`,
// the submodules and the handler.
module_t submod_module = { "submod", "A generic submodule description", "Sub module", {}, test_submod_func };

// Define a root module that contains the submodule.
module_t root_module = { "root", "Root module description", "", { std::move(submod_module) }, nullptr };

// Register the root module (and all its submodules recursively).
cf_register_module(root_module);
```

In this example:
- `root.submod` can be used in the customfetch configuration file.
- The parent module `root` does not have a handler, so it will return `(unknown/invalid module)`, and `customfetch -l` marks it as `(group)`.
- A dotted name registers that full path as-is: `{ "root.submod", "A generic submodule description", "Sub module", {}, test_submod_func }` alone would also give `root.submod`.
- A plugin's module replaces the core one with the same name, e.g. `gpu.name`, and it can add its own to a core group, e.g. `os.mine`. If two plugins register the same name, the first one loaded wins and customfetch prints a warning.
- The core modules don't use the replaced ones: with your own `cpu.name`, `$<cpu>` still shows the core name, so replace `cpu` too.

---

## 3. Building the Plugin
> [!Note]
> The build command shown is for Linux/Unix systems. Windows and macOS may require different compiler flags and file extensions (`.dll` for Windows, `.dylib` for macOS).

You can build a plugin using any build system, but a simple compiler command works fine:

```bash
c++ test-plugin.cc -std=c++20 -shared -fPIC -I/usr/include/libcufetch -o test-plugin.so
```

On macOS, add `-undefined dynamic_lookup`, since the customfetch symbols are only resolved when the plugin is loaded.
On Android (Termux), add `-lcufetch`, since its linker only finds them in the libraries that the plugin itself links.

If you defined this in your manifest’s `build-steps` plugin section, `cufetchpm` can build it automatically when installing.

---

## 4. Trying Out the Plugin
Now save and commit all your changes and `git push` to the remote repository.
To install your plugin, you need to run:
```bash
$ cufetchpm install <your-git-repo-url>
```

If `cufetchpm` doesn't report any errors, congratulations!
To try out your plugin, run:
```bash
$ customfetch -nm "\$<root.submod>"
Sub module
```

## Tips and Troubleshooting

- Ensure your handler functions take a `const callback_info_t*` and return a `Result` of one of the types above.
- Handlers can run at the same time on several threads, one for each layout line, unless the user sets `async = false`.
  Protect what your handlers share, such as a cache, with a `std::mutex`, and don't hold it while you call `parse()`.
- Always call `cf_register_module()` for your top-level modules.
- When debugging, use `--debug=1` to view additional logs from your plugin.
- If your plugin doesn't load, verify symbol exports with:
```bash
nm -D test-plugin.so | grep "start"
```
