# lwlog

lwlog is a C++17 logging library for console, file and custom outputs. Each sink compiles its output pattern when you set it. You can format and write on the calling thread or hand that work to a background thread.

[Build](#build-and-install) · [Loggers](#choosing-a-logger) · [Patterns](#formatting) · [Async logging](#asynchronous-logging) · [Sinks](#multiple-sinks) · [Custom fields](#custom-fields) · [Buffer sizes](#buffer-sizes) · [Benchmarks](#benchmarks)

## Quick start

Save this as `main.cpp`. The logger name, severity and message each have their own place in the output.

```cpp
#include <lwlog.h>

int main()
{
    lwlog::console_logger log{"server"};
    log.set_pattern("[{name}] [%l] %v");

    log.info("Listening on port {}", 8080);
    log.warning("Retry {} of {}", 2, 3);
}
```

```text
[server] [info] Listening on port 8080
[server] [warning] Retry 2 of 3
```

There are two formatting steps. The message uses `{}` to insert arguments in order. The sink pattern uses `%v` or `{message}` to place that message in the final line. Change the pattern once to change how every subsequent line looks.

## Build and install

This guide covers the `pattern_compiler` branch. Use CMake 3.16 or newer and a C++17 compiler with standard library support for `std::filesystem` and floating-point `std::to_chars`. lwlog builds a static library. Its [CMake target](CMakeLists.txt) carries the include path and thread dependency.

### Build the library and sandbox

```sh
git clone --branch pattern_compiler https://github.com/ChristianPanov/lwlog.git
cd lwlog
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The [sandbox](Sandbox/Sandbox.cpp) demonstrates asynchronous console logging. Run `./build/lwlog_sandbox` with a single-configuration generator or `.\build\Release\lwlog_sandbox.exe` with Visual Studio.

### Use a source checkout

Put the checkout at `external/lwlog` in your application and place the quick start beside this `CMakeLists.txt`.

```cmake
cmake_minimum_required(VERSION 3.16)
project(example LANGUAGES CXX)

add_subdirectory(external/lwlog EXCLUDE_FROM_ALL)
add_executable(example main.cpp)
target_link_libraries(example PRIVATE lwlog::lwlog_lib)
```

From your application's root directory, build the example.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

### Use an installed package

From the lwlog checkout, install the build into a prefix of your choice.

```sh
cmake --install build --config Release --prefix "$PWD/install"
```

Set `LWLOG_PREFIX` to that absolute installation path when configuring the application. This example uses the default `include` install directory.

```cmake
cmake_minimum_required(VERSION 3.16)
project(example LANGUAGES CXX)

list(PREPEND CMAKE_PREFIX_PATH "${LWLOG_PREFIX}")
find_package(lwlog_lib CONFIG REQUIRED)

add_executable(example main.cpp)
target_link_libraries(example PRIVATE lwlog::lwlog_lib)
target_include_directories(example PRIVATE "${LWLOG_PREFIX}/include/lwlog")
```

```sh
cmake -S . -B build -DLWLOG_PREFIX=/absolute/path/to/lwlog/install -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The extra include directory lets `#include <lwlog.h>` and the library's internal includes resolve together. The installed target currently exports only the parent `include` directory. The source checkout already provides the right include path.

## Choosing a logger

The [convenience aliases](lwlog/include/lwlog.h) use the default buffer sizes and flush after each write. Use a string literal for the logger name. The logger stores a `std::string_view` and needs the name to stay alive. Keep the logger at a stable address because its sinks refer to the name field.

| Destination | Synchronous | Asynchronous |
| --- | --- | --- |
| Standard output | `lwlog::console_logger` | `lwlog::async_console_logger` |
| File | `lwlog::file_logger` | `lwlog::async_file_logger` |
| Your choice of sinks | `lwlog::basic_logger<Sinks...>` | `lwlog::async_logger<Sinks...>` |

All six aliases have an `_mt` variant. Read [Thread safety](#thread-safety) before sharing a logger. To write to standard error, use `lwlog::basic_logger<lwlog::sinks::stderr_sink>`.

### Levels and raw logging

Use `trace`, `debug`, `info`, `warning`, `error` or `critical`. A filter selects individual levels. Selecting `warning` alone also excludes `error` and `critical`. Combine the levels you want with `|`.

```cpp
#include <lwlog.h>

int main()
{
    lwlog::console_logger log{"worker"};
    log.set_pattern("[%l] %v");
    log.set_level_filter(lwlog::level::warning | lwlog::level::error);

    log.info("Starting");                 // Filtered out
    log.warning("Queue is {}% full", 90);
    log.error("Write failed");
    log.raw("End of report\n");
}
```

`level::all` is the default. Use `level::none` to suppress all leveled messages. The logger forwards its filter to the sinks currently attached. Each sink checks its own filter after message formatting, so a filtered call can still evaluate arguments, enter the queue and incur formatting work.

`raw()` sends the supplied text directly to every sink, bypassing level checks, argument substitution and pattern formatting. Supply your own newline. An asynchronous logger still queues raw messages.

## Formatting

### Message arguments

`log.info("Loaded {} in {} ms", "map.bin", 12)` produces the message `Loaded map.bin in 12 ms`. Only the exact pair `{}` consumes an argument. Missing arguments leave their placeholders visible. Extra arguments are captured but produce no additional text. Indexed placeholders and format specifications such as `{:.2f}` stay literal.

| Argument | How lwlog handles it |
| --- | --- |
| `bool`, `char` | Prints `true` or `false`, or a single character |
| Signed and unsigned integers | Preserves 8-, 16-, 32- and 64-bit widths and prints decimal values |
| `float`, `double`, `long double` | Uses general floating-point formatting and converts `long double` to `double` |
| C strings, `std::string`, `std::string_view` | Copies the text into the argument buffer. A null C-string pointer represents empty text |

Use a literal for the message template. Pass changing text as an argument, for example `log.info("User {}", username)`. The message wrapper stores a view, and passing a `std::string` directly as the template can leave that view dangling. See [buffer sizes](#logger-configuration) for the argument budget.

### Sink patterns

`set_pattern()` parses a pattern into a list of instructions for each attached sink. The [executor](lwlog/include/details/pattern/executor/execute.h) reuses those instructions for each record. Normal records get a trailing newline automatically.

```cpp
#include <lwlog.h>

int main()
{
    lwlog::console_logger log{"renderer"};
    log.set_pattern("[%T.%e] [{name}] .level([{level:^10}]) %$:%# .cyan(%v)");
    log.debug("Frame {} took {} ms", 17, 8.5);
}
```

**Use `{name}` for the logger name.** The current default pattern is `[%d, %T] [%l] [%n]: %v`. The parser treats `%n` as literal text. Set a pattern such as `[%F %T] [%l] [{name}] %v` to show the full date and name.

| Field | Alias | Meaning |
| --- | --- | --- |
| `{name}` | — | Logger name, registered as a custom field |
| `{level}` | `%l` | Lowercase severity |
| `{message}` | `%v` | Formatted message |
| `{thread}` | `%t` | Calling thread ID, including in async mode |
| `{process}` | `%p` | Process ID |
| `{line}` | `%#` | Source line |
| `{path}` | `%@` | Source path reported by the compiler |
| `{file}` | `%$` | Source filename |
| `{func}` | `%!` | Calling function |
| `{topic}` | `%.` | Current topic |
| `{full_topic}` | `%,` | Topic path. See the [current limitation](#topics) before use |

Source locations come from compiler builtins. The fallback for MSVC versions before 19.29 supplies empty metadata. The async worker treats records with uninitialized metadata as raw messages.

### Date and time fields

| Field | Alias | Example |
| --- | --- | --- |
| `{date}` | `%F` | `2026-12-24` |
| `{date_short}` | `%D` | `12/24/26` |
| `{year}`, `{year_short}` | `%Y`, `%y` | `2026`, `26` |
| `{month}` | `%m` | `12` |
| `{month_name}`, `{month_name_short}` | `%B`, `%b` | `December`, `Dec` |
| `{day}` | `%d` | `24` |
| `{weekday}`, `{weekday_short}` | `%A`, `%a` | `Thursday`, `Thu` |
| `{time}` | `%T` | `17:42:10` |
| `{24_clock}`, `{12_clock}` | `%R`, `%r` | `17:42`, `05:42:10pm` |
| `{ampm}` | `%P` | `pm` |
| `{hour_24}`, `{hour_12}` | `%H`, `%I` | `17`, `05` |
| `{minute}`, `{second}` | `%M`, `%S` | `42`, `10` |
| `{millisec}` | `%e` | `123` |
| `{microsec}` | `%f` | `123456` |
| `{nanosec}` | `%E` | `123456789` |

Fractional fields show digits within the current second. Choose one, for example `%T.%f`. The number of digits does not guarantee clock accuracy. The 12-hour fields currently show midnight as `00`.

UTC is the default. With the source checkout, add `target_compile_definitions(lwlog_lib PUBLIC LWLOG_LOCALTIME)` after `add_subdirectory` to use local time. For an installed build, define `LWLOG_LOCALTIME` consistently for the library and consumers. The local UTC offset is cached at initialization and can become stale across daylight-saving changes.

### Alignment and colors

After the colon, use `<` for left alignment, `>` for right alignment or `^` for centering, followed by a width. Width is a minimum measured in bytes, up to 255. Longer values pass through intact. Put an optional fill character before the alignment symbol. The default is a space.

| Pattern | Result for an info record |
| --- | --- |
| `{level:_<8}` | `info____` |
| `{level:_>8}` | `____info` |
| `{level:_^8}` | `__info__` |
| `{%l:*>8}` | `****info` |

Use `.red(text)`, `.dark_green(text)`, `.bg_blue(text)` or `.bg_dark_cyan(text)`. The available names are `black`, `white`, `grey`, `red`, `green`, `yellow`, `blue`, `magenta` and `cyan`. Use `.level(%l)` to choose a color by severity. Console sinks emit ANSI sequences. The file sink retains the enclosed text without the pattern's color codes.

Keep color groups separate. Nesting is unsupported. A backslash escapes the next pattern character, so `R"(\%v = %v)"` prints a literal `%v` followed by the message.

> Keep patterns within the [32-instruction limit](lwlog/include/details/pattern/pattern_instruction.h). Fields, literal spans, color changes, resets and the trailing newline can all consume slots. The pattern compiler does not check for overflow. Use short, trusted patterns.

## Asynchronous logging

Use `async_console_logger` or `async_file_logger` for one producer. Choose `async_console_logger_mt` or `async_file_logger_mt` for several producers. Each async logger owns one bounded queue and one worker thread.

```cpp
#include <lwlog.h>
#include <memory>
#include <string>

int main()
{
    auto log = std::make_unique<lwlog::async_file_logger_mt>("api", "logs/api.log");
    log->set_pattern("[%T.%f] [%t] [{name}] [%l] %v");

    std::string route = "/health";
    log->info("GET {} returned {}", route, 200);
}
```

The producer captures the timestamp, cached thread ID, source location, topic index and typed arguments. The worker decodes the arguments, converts the timestamp, checks each sink's level filter and renders the selected patterns. After all producers stop, destroying the logger drains accepted messages and joins its worker.

**Keep the message template and raw text alive until the worker consumes them.** Queue entries hold views of those strings. In the example above, the template is a literal and `route` is copied as an argument, so `route` can go out of scope immediately.

### Queue and overflow policies

`lwlog::asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>` controls the queue and worker. The defaults are `block_overflow_policy`, `default_async_queue_size` (1,024 entries) and `default_thread_affinity` (no affinity request).

| Policy | When the queue is full |
| --- | --- |
| `lwlog::block_overflow_policy` | The producer spins until a slot becomes available. Also called `lwlog::default_overflow_policy`. |
| `lwlog::discard_new_overflow_policy` | The producer drops the incoming message. The logging call returns no delivery status. |

Capacity must be a nonzero power of two. Queue storage lives inside the logger, so consider heap allocation for a large queue. The optional third parameter requests worker affinity. Windows and Linux use a CPU mask. macOS uses an affinity tag.

### Thread safety

- `single_threaded_policy` selects a single-producer, single-consumer queue for async logging.
- `multi_threaded_policy` selects a multi-producer, single-consumer queue. Producers serialize insertion with an atomic flag. The worker consumes entries in queue order.
- **For synchronous logging, externally serialize shared calls or give each thread its own logger and sinks.** The synchronous `_mt` aliases use atomic filters and locks for configuration, but formatting still reuses mutable message and pattern buffers.
- Configure sinks, topics, patterns and custom fields before starting producers. Avoid changing them while a worker may still be reading them. Keep each sink on one output thread unless you supply synchronization.

### Timestamp capture

Synchronous records use the system clock. On x86-64, the [async clock](lwlog/include/details/os/async_clock.cpp) checks for an invariant timestamp counter (TSC) and calibrates it at startup. When calibration succeeds, the producer reads the counter with `RDTSC` and the worker converts ticks to wall time. The worker periodically refreshes the wall-clock reference as it processes events.

The first calibration includes two 20 ms waits. Construct the logger before entering a latency-sensitive loop. Unsupported targets, including ARM64, and failed startup checks use the system clock automatically. No clock selection macro or extra timer thread is required.

## Logger configuration

Use `lwlog::synchronous_policy` to format and write on the calling thread, or `lwlog::asynchronous_policy<>` to use the default queue and worker.

The full template is `lwlog::logger<BufferLimits, LogExecutionPolicy, FlushPolicy, ThreadingPolicy, Sinks...>`. This example uses a larger queue, drops new messages on overflow and gives the file sink a 64 KiB buffer.

```cpp
#include <lwlog.h>
#include <memory>

using limits = lwlog::memory_buffer_limits<
    lwlog::pattern_limit<256>,
    lwlog::message_limit<128>,
    lwlog::argument_limit<64>,
    lwlog::arg_count_limit<4>,
    lwlog::conv_limit<64>
>;

using file_log = lwlog::logger<
    limits,
    lwlog::asynchronous_policy<lwlog::discard_new_overflow_policy, 4096>,
    lwlog::buffered_flush_policy<64 * 1024>,
    lwlog::single_threaded_policy,
    lwlog::sinks::file_sink
>;

int main()
{
    auto log = std::make_unique<file_log>("metrics", "metrics.log");
    log->set_pattern("[%F %T] %v");
    log->info("Frame {} took {} ms", 17, 8.5);
}
```

### Buffer sizes

The five values above match [`lwlog::default_memory_buffer_limits`](lwlog/include/buffer_limits.h).

| Setting | Default | What it controls |
| --- | ---: | --- |
| `pattern_limit` | 256 | Inline bytes for the pattern source and rendered output, each of which can grow |
| `message_limit` | 128 | Inline bytes for the formatted message, which can grow |
| `argument_limit` | 64 | Bytes contributed per argument to the shared capture buffer |
| `arg_count_limit` | 4 | Multiplier used to size that buffer |
| `conv_limit` | 64 | Fixed scratch space for pattern conversions and custom callbacks |

The [argument buffer](lwlog/include/details/argument_formatter/argument_buffer.h) holds `arg_count × (argument + 3)` bytes, or **268 bytes** by default. A scalar uses one type byte plus its stored width. A string uses one type byte, two length bytes and its text. For example, a 32-bit integer and a 20-byte string use 28 bytes together.

> Size the buffer for the entire argument list. Both logging modes use it. The current encoder can truncate a string to all remaining space without reserving room for later arguments. A later write can then exceed the buffer. Bound variable-length inputs before logging and keep the total within capacity. Keep the argument count at or below 255 and the encoded size at or below 65,535 bytes, even with custom limits.

### File output and flushing

`lwlog::file_logger log{"audit", "logs/audit.log"}` opens the file in append mode. The writer attempts to create the immediate parent directory. Create any higher-level directories first. If the file fails to open, the writer skips output.

Each open file writer owns a buffer for the lifetime of its stream. Immediate flushing and the default buffered configuration each allocate 4 MiB per open file. Console sinks request buffering from the C runtime for `stdout` or `stderr`.

| Flush policy | Behavior |
| --- | --- |
| `lwlog::immediate_flush_policy` | Calls `std::fflush` after each write. This is `lwlog::default_flush_policy` and the default for all convenience aliases. |
| `lwlog::buffered_flush_policy<N>` | Requests an `N`-byte buffer and leaves flushing to the C runtime and file close. `buffered_flush_policy<>` defaults to 4 MiB. |

Async queueing and stream buffering are independent. In async mode, immediate flushing happens when the worker writes. The producer can return before that write. Flushing a C stream alone does not guarantee durable storage.

## Multiple sinks

### Select sinks at compile time

Pass sink templates to `basic_logger` or `async_logger`. Here the file sink takes the path and the console sink uses its default constructor.

```cpp
#include <lwlog.h>

int main()
{
    using logger = lwlog::basic_logger<lwlog::sinks::stdout_sink, lwlog::sinks::file_sink>;
    logger log{"app", "logs/app.log"};
    log.set_pattern(".level([%l]) [{name}] %v");
    log.sinks().at(1)->set_level_filter(lwlog::level::error | lwlog::level::critical);

    log.info("Started");            // Console only
    log.error("Connection lost");   // Console and file
}
```

### Attach sinks at runtime

Use `add_sink` and `remove_sink` with a `lwlog::sink_ptr`. You can also pass a `lwlog::sink_list` or a pair of sink iterators to the logger constructor.

```cpp
#include <lwlog.h>
#include <memory>

int main()
{
    using file_sink = lwlog::sinks::file_sink<
        lwlog::default_memory_buffer_limits,
        lwlog::buffered_flush_policy<>,
        lwlog::single_threaded_policy
    >;

    lwlog::console_logger log{"service"};
    log.set_pattern("[%l] %v");

    auto file = std::make_shared<file_sink>("service.log");
    file->set_pattern("[%F %T] [%l] %v");
    log.add_sink(file);
    log.info("Ready");
    log.remove_sink(file);
}
```

A newly attached sink keeps its own configuration. Logger-wide setters affect all sinks attached at the time of the call. The constructor registers `{name}` on its template-created sinks. For a runtime sink, register a long-lived string variable as a custom field named `name` before setting its pattern.

## Custom fields

Register a field by its bare name **before** calling `set_pattern`. Unresolved fields become literal text during compilation. If you add a field later, set the pattern again.

```cpp
#include <lwlog.h>
#include <string>

int main()
{
    std::string state = "starting";
    lwlog::console_logger log{"worker"};
    log.add_custom_field("state", state);
    log.set_pattern("[{state}] %v");

    log.info("Loading configuration");
    state = "ready";
    log.info("Waiting for work");
}
```

```text
[starting] Loading configuration
[ready] Waiting for work
```

[Custom fields](lwlog/include/details/pattern/custom_field.h) refer to variables of type `bool`, `int`, `float`, `double`, `std::string` or `std::string_view`. Keep the name and referenced variable alive while the sink uses them. Async workers read fields when rendering. Pass changing values as message arguments when you need a snapshot at the call site.

For a custom representation, pass a function pointer as the third argument. Write at most `size` bytes and return the number written. This example renders a boolean as `up` or `down`.

```cpp
#include <lwlog.h>
#include <cstring>

std::size_t format_status(const lwlog::details::custom_value& value,
                          char* out, std::size_t size)
{
    const bool up = std::get<std::reference_wrapper<bool>>(value).get();
    const std::string_view text = up ? "up" : "down";
    if (text.size() > size) return 0;
    std::memcpy(out, text.data(), text.size());
    return text.size();
}

int main()
{
    bool online = true;
    lwlog::console_logger log{"network"};
    log.add_custom_field("status", online, format_status);
    log.set_pattern("[{status}] %v");
    log.info("Gateway");
}
```

## Topics

Use `start_topic` before logging with `{topic}`. Keep topic names alive. This synchronous example returns from a child topic to its parent.

```cpp
#include <lwlog.h>

int main()
{
    lwlog::console_logger log{"engine"};
    log.start_topic("engine");
    log.set_pattern("[{topic}] %v");
    log.start_topic("graphics");
    log.info("Loaded shaders");
    log.end_topic();
    log.info("Ready");
}
```

```text
[graphics] Loaded shaders
[engine] Ready
```

The separator defaults to `/` and can be changed with `set_topic_separator`. The registry uses an 8-bit index. Leave a valid topic active when rendering a topic field. Ending the root topic underflows that index.

**Current limitation.** Avoid `{full_topic}` and `%,` on this branch. The [field resolver](lwlog/include/details/pattern/executor/field_resolver.h) returns a view into a temporary string for the joined path.

## Creating your own sink

Derive from `lwlog::sinks::sink<EnableAnsiColors, BufferLimits, ThreadingPolicy>` and implement both `sink_it` overloads. The first receives a record, the second receives raw text. This sink sends both to `std::clog`.

```cpp
#include <lwlog.h>
#include <iostream>

template<typename BufferLimits, typename FlushPolicy, typename ThreadingPolicy>
class clog_sink : public lwlog::sinks::sink<false, BufferLimits, ThreadingPolicy>
{
public:
    void sink_it(const lwlog::details::record& record) override
    {
        sink_it(this->m_pattern.compile(record));
    }

    void sink_it(std::string_view text) override
    {
        std::clog << text;
    }
};

int main()
{
    lwlog::basic_logger<clog_sink> log{"app"};
    log.set_pattern("[{name}] %v");
    log.info("Ready");
    log.raw("Done\n");
}
```

Consume or copy the formatted view before the sink reuses its buffer. A custom sink controls its own output and flushing. The example uses the stream's normal buffering.

## Performance

For a fixed output layout, configure the pattern once. Each sink keeps its own compiled instructions and output buffer. Numeric message arguments use `std::to_chars` directly in the message buffer. Small messages can stay in inline storage, while longer messages and output lines can allocate. Changing the pattern or adding sinks also has a setup cost.

For file throughput, try buffered flushing first. For async bursts, size the queue for the gap between incoming and outgoing messages. Larger queues absorb longer bursts but increase memory use, especially when you also increase the argument budget per entry.

## Benchmarks

The [earlier picobench comparisons](https://github.com/ChristianPanov/lwlog/blob/2b5c1d7741d556d03021dc829b8f3d6c659f14f0/README.md#benchmarks) are historical. The current sandbox demonstrates the API and times a single call. To measure this branch, warm up the logger, time batches of calls and report producer latency separately from the time to drain the queue and close the output. Compare runs with the same pattern, sink, flush policy and number of delivered messages.

## Platforms and compilers

[![Windows (master)](https://github.com/ChristianPanov/lwlog/actions/workflows/windows.yml/badge.svg?branch=master)](https://github.com/ChristianPanov/lwlog/actions/workflows/windows.yml)
[![Linux (master)](https://github.com/ChristianPanov/lwlog/actions/workflows/linux.yml/badge.svg?branch=master)](https://github.com/ChristianPanov/lwlog/actions/workflows/linux.yml)
[![macOS (master)](https://github.com/ChristianPanov/lwlog/actions/workflows/macOS.yml/badge.svg?branch=master)](https://github.com/ChristianPanov/lwlog/actions/workflows/macOS.yml)

The badges above track `master`. The [workflow definitions](.github/workflows) cover these build configurations. See the [Actions runs](https://github.com/ChristianPanov/lwlog/actions) for results by branch.

| Platform | Toolchains |
| --- | --- |
| Windows x64 | MSVC, Clang, MinGW (MINGW64 and UCRT64) |
| Linux x64 | GCC, Clang, Intel oneAPI |
| Linux ARM64 | GCC, Clang |
| macOS | Apple Clang |

<details>
<summary>Project quality reports</summary>

[![Codacy Badge](https://api.codacy.com/project/badge/Grade/05f2384593ed49bbaa51fa2516793d99)](https://app.codacy.com/gh/ChristianPanov/lwlog?utm_source=github.com&utm_medium=referral&utm_content=ChristianPanov/lwlog&utm_campaign=Badge_Grade)
[![CodeFactor](https://www.codefactor.io/repository/github/christianpanov/lwlog/badge)](https://www.codefactor.io/repository/github/christianpanov/lwlog)
[![SonarCloud](https://sonarcloud.io/images/project_badges/sonarcloud-black.svg)](https://sonarcloud.io/summary/new_code?id=ChristianPanov_lwlog)
[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=ChristianPanov_lwlog&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=ChristianPanov_lwlog)
[![Bugs](https://sonarcloud.io/api/project_badges/measure?project=ChristianPanov_lwlog&metric=bugs)](https://sonarcloud.io/summary/new_code?id=ChristianPanov_lwlog)
[![Code Smells](https://sonarcloud.io/api/project_badges/measure?project=ChristianPanov_lwlog&metric=code_smells)](https://sonarcloud.io/summary/new_code?id=ChristianPanov_lwlog)
[![Vulnerabilities](https://sonarcloud.io/api/project_badges/measure?project=ChristianPanov_lwlog&metric=vulnerabilities)](https://sonarcloud.io/summary/new_code?id=ChristianPanov_lwlog)
[![Security Rating](https://sonarcloud.io/api/project_badges/measure?project=ChristianPanov_lwlog&metric=security_rating)](https://sonarcloud.io/summary/new_code?id=ChristianPanov_lwlog)
[![Maintainability Rating](https://sonarcloud.io/api/project_badges/measure?project=ChristianPanov_lwlog&metric=sqale_rating)](https://sonarcloud.io/summary/new_code?id=ChristianPanov_lwlog)
[![Technical Debt](https://sonarcloud.io/api/project_badges/measure?project=ChristianPanov_lwlog&metric=sqale_index)](https://sonarcloud.io/summary/new_code?id=ChristianPanov_lwlog)

</details>

## Why yet another logging library?

_Another logging library, how boring, right, as If we don't see a new one each week. So why do I keep shoving it down your throats for a drop of recognition? I will cut short on the speed or code simplicity that every other logging library boasts about. The actual importance of the library lies within its meaning to me. This library has served as a pivotal factor in my journey to becoming a software craftsman. I can say that I am proud of what I've made, for it's an extension of my essence, a reflection of my discipline, perseverance, my desire for perfection and improvement, most importantly, of my love of the process, love of the craft. Anything born of these qualities sheds its ugly skin, and something better emerges from within, a natural consequence of loving the journey more than the destination itself - inevitable metamorphosis to something greater._

_No matter what you do or say, there will always be people who hold a different view. It might always happen that you were in the wrong or that you could have done better. Anyone could take away the joy of your creation. However, no one can take away the hours you've spent crafting it, no one can take away the hours you've spent studying and learning in the process, no one can take away the times when you've felt the pride-inducing adrenaline rush when you faced a challenge that was out of your league, were stubborn enough not to give up, and actually did it. No one can take away any of that, any of the things that should make you proud. That's what real craftsmanship is - taking pride in what you do with all your heart and being too stubborn to give up on the currently impossible, it is an act of self expression that transcends simple interest and mindless action._

## License

[MIT](LICENSE)
