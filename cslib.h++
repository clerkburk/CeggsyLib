// Including every single header that might ever be needed
#include <functional>
#include <filesystem>
#include <expected>
#include <fstream>
#include <cstring>
#include <sstream>
#include <utility>
#include <ranges>
#include <random>
#include <vector>
#include <chrono>
#include <thread>
#include <future>
#include <array>


#pragma once
/*
  Include this header file only once pwease. No support for
  linking and stuff.
  Prevent multiple inclusions of this header file
*/

#define CPLUSPLUSERRORMAKER_HELPER(x) #x
#define CPLUSPLUSERRORMAKER(x) CPLUSPLUSERRORMAKER_HELPER(x)
static_assert(__cplusplus >= 202002L, "Requires C++20 or newer. Current version is " CPLUSPLUSERRORMAKER(__cplusplus));



namespace cslib {
  // Jack of all trades (Helper functions and classes)

  // Other
  using str_t = std::string;
  using strv_t = std::string_view;
  template <typename T>
  using sptr = std::shared_ptr<T>;
  template <typename T>
  using uptr = std::unique_ptr<T>;
  namespace stdfs = std::filesystem;
  template <typename T>
  using opt = std::optional<T>;
  inline constexpr auto NOOPT = std::nullopt;
  #define MACRO inline constexpr auto // Example MACRO pi = 3.14; instead of #define pi 3.14
  inline constexpr bool IS_WINDOWS = [] {
    #ifdef _WIN32
      return true;
    #else
      return false;
    #endif
  }();

  // Concepts
  template <typename T>
  concept Streamable = requires(T&& a, std::ostream& os) {
    { os << a } -> std::same_as<std::ostream&>;
  };
  template <typename C, typename K = typename C::value_type>
  concept Iterable = requires(C&& c) {
    { std::begin(c) } -> std::same_as<typename C::iterator>;
    { std::end(c) } -> std::same_as<typename C::iterator>;
    { *std::begin(c) } -> std::convertible_to<K>;
  };
  template <typename T>
  concept StringLike = std::is_convertible_v<T, strv_t>;
  template <typename T>
  concept Number = std::is_arithmetic_v<T>;



  std::future<void> sleep_async(size_t milliseconds) noexcept {
    /*
      Asynchronous sleep for the given duration
      Example:
        co_await cslib::sleep_async(1000); // Sleep for 1 second
    */
    return std::async(std::launch::async, [milliseconds]() {
      std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    });
  }



  template <Streamable... Ts>
  str_t to_str(Ts&&... streamable) noexcept {
    std::ostringstream oss;
    (oss << ... << std::forward<Ts>(streamable));
    return oss.str();
  }
  inline constexpr str_t c2s(const char c) noexcept {
    return std::string(1, c);
  }
  template <Number T>
  inline constexpr str_t i2s(const T& number) noexcept {
    return std::to_string(number);
  }
  inline constexpr str_t sv2s(strv_t strv, size_t size = 0) noexcept {
    if (strv.data() == nullptr)
      return "";
    return str_t(strv.data(), size == 0 ? strv.length() : size);
  }



  std::expected<str_t, int> sh_call(strv_t command) noexcept {
    /*
      Non-blocking system call that returns the
      output of the command. Returns exit code
      upon failure.
      Important Note:
        This method is VERY prone to injections
    */
    std::array<char, 128> buffer = {};
    str_t result;
    int exitCode = -1;
    FILE* pipe = popen(command.data(), "r"); // Windows has macro to allow go without '_' prefix
    if (!pipe)
      return std::unexpected(exitCode);
    while (fgets(buffer.data(), buffer.size(), pipe) != nullptr)
      result += buffer.data();
    exitCode = pclose(pipe); // Windows has macro to allow go without '_' prefix
    if (exitCode != 0)
      return std::unexpected(exitCode);
    return result;
  }



  inline constexpr bool contains(auto&& lookIn, auto&& lookFor) {
    /*
      Checks if element `_lookFor` is in `_lookIn` and
      if so, returns a ptr to the first instance of
      `_lookFor` or nullptr if not found.
      Note:
        No noexcept because we don't know how the
        equal-operator behaves
    */
    for (const auto& item : lookIn)
      if (item == lookFor)
        return true;
    return false;
  }
  inline constexpr bool have_common(auto&& cont1, auto&& cont2) {
    /*
      Checks if any element in `_cont1` is also in `_cont2`
      Note:
        No noexcept because contains() might throw
    */
    for (const auto& item : cont1)
      if (contains(cont2, item))
        return true;
    return false;
  }



  template <Number T>
  std::vector<T> range(const T& from, const T& to, const T& step = 1) {
    /*
      Generate a range of numbers from `from` to `to`
      (exclusive) with a step size of `step`.
    */
    if (step <= 0)
      throw std::invalid_argument("step must be > 0 (swap first and second parameter for reverse counting)");
    if constexpr (std::is_floating_point_v<T>) {
      if (std::isnan(from) || std::isnan(to) || std::isnan(step))
        throw std::invalid_argument("can't handle NaN as value");
      if (!std::isfinite(from) || !std::isfinite(to) || !std::isfinite(step))
        throw std::invalid_argument("can't handle infinite as value");
    }
    if (from < to)
      return std::views::iota(from, to) | std::views::stride(step) | std::ranges::to<std::vector<T>>();
    else if (from > to)
      return std::views::iota(from, to) | std::views::stride(step) | std::views::reverse | std::ranges::to<std::vector<T>>();
    return std::vector<T>(); // from == to
  }
  template <Number T>
  std::vector<T> range(const T& to, const T& step = 1) {
    /*
      Generate a range of numbers from `0` to `to`
      (exclusive) with a step size of `1` or `-1`.
    */
    return range(T(0), to, step);
  }



  template <typename F, typename... Args>
  requires std::invocable<F, Args...>
  std::expected<std::invoke_result_t<F, Args...>, std::exception_ptr> retry(F&& f, size_t maxAttempts, size_t delayMs, Args&&... args) noexcept {
    /*
      Retry a function up to `maxAttempts` times
      Note:
        If maxAttempts is 0, returns std::unexpected
        with nullptr exception_ptr (no value but also no error)
      Example:
        auto func = [] {
          // Do something that might fail
        };
        cslib::retry(func, 3, 100, ...);
    */
    while (maxAttempts-- > 0) {
      try {
        if constexpr (std::is_void_v<std::invoke_result_t<F, Args...>>) {
          std::invoke(std::forward<F>(f), std::forward<Args>(args)...);
          return {};
        }
        else
          return std::invoke(std::forward<F>(f), std::forward<Args>(args)...);
      }
      catch (...) {
        if (maxAttempts == 0)
          return std::unexpected(std::current_exception());
        std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
      }
    }
    return std::unexpected(std::current_exception()); // Is nullptr
  }



  template <Iterable T, Streamable U>
  str_t stringify_container(const T& iterable) {
    /*
      Convert a iterable to a string representation.
      Note:
        No noexcept because we don't know if something
        internally would throw
      Example:
        cslib::stringify_container({1, 2, 3}); // "{1, 2, 3}"
    */
    str_t result = "{";
    for (const U& item : iterable)
      result += to_str(item) + ", ";
    if (result.length() > 1) { // If there are items
      result.pop_back(); // Remove the last comma
      result.pop_back(); // Remove the last space
    }
    result += "}";
    return result;
  }



  std::vector<str_t> separate(strv_t strv, strv_t delimiter = "") noexcept {
    std::vector<str_t> tokens;
    for (std::ranges::subrange<const char*>&& part : strv | std::views::split(delimiter))
      tokens.emplace_back(part.begin(), part.end());
    return tokens;
  }



  int roll_dice(int min, int max) noexcept {
    /*
      Minimum and maximum value and returns a random
      number between them (inclusive).
      Example:
        cslib::roll_dice(1, 6); // Returns a random number
        between 1 and 6 (inclusive)
    */
    if (min > max)
      std::swap(min, max);
    thread_local static std::mt19937 generator(std::random_device{}());
    std::uniform_int_distribution<int> distribution(min, max);
    return distribution(generator);
  }



  class StreamConfigGuard { public:
    // Uses RAII to restore stream configs
    std::ios& stream;
    std::ios::fmtflags flags;
    std::streamsize prec;
    char fill;
    std::ios::iostate rdstate;
    std::ios::iostate exceptions;
    std::locale loc;
    std::ostream* tie;
    std::streampos gpos;
    std::streampos ppos;

    StreamConfigGuard(const StreamConfigGuard&) = delete;
    StreamConfigGuard(StreamConfigGuard&&) = delete;
    StreamConfigGuard& operator=(const StreamConfigGuard&) = delete;
    StreamConfigGuard& operator=(StreamConfigGuard&&) = delete;
    explicit StreamConfigGuard(std::ios&&) = delete;
    explicit StreamConfigGuard(std::ios& s) noexcept :
      stream(s),
      flags(s.flags()),
      prec(s.precision()),
      fill(s.fill()),
      rdstate(s.rdstate()),
      exceptions(s.exceptions()),
      loc(s.getloc()),
      tie(s.tie()) {
      if (auto* in = dynamic_cast<std::istream*>(&s))
        gpos = in->tellg();
      else if (auto* out = dynamic_cast<std::ostream*>(&s))
        ppos = out->tellp();
    }
    ~StreamConfigGuard() noexcept {
      stream.flags(flags);
      stream.precision(prec);
      stream.fill(fill);
      stream.exceptions(exceptions);
      stream.imbue(loc);
      stream.tie(tie);
      stream.clear(rdstate); // restore stream state bits
      try {
        if (auto* in = dynamic_cast<std::istream*>(&stream); in && gpos != std::streampos(-1))
          in->seekg(gpos);
        else if (auto* out = dynamic_cast<std::ostream*>(&stream); out && ppos != std::streampos(-1))
          out->seekp(ppos);
      } catch (...) { /* ignore */ } // don't rethrow
    }
  };



  std::vector<char> read_data(std::istream& inStream) {
    if (inStream.eof())
      return std::vector<char>();
    const StreamConfigGuard scg(inStream);
    inStream.exceptions(std::ios::failbit | std::ios::badbit);
    return std::vector<char>{std::istreambuf_iterator<char>(inStream), std::istreambuf_iterator<char>()};
  }
  void do_io(std::istream& inStream, std::ostream& outStream) {
    std::vector<char> data = read_data(inStream);
    const StreamConfigGuard scgi(inStream);
    const StreamConfigGuard scgo(outStream);
    outStream.exceptions(std::ios::failbit | std::ios::badbit);
    outStream.write(data.data(), data.size());
    outStream.flush();
  }



  class TimeStamp { public:
    /*
      A wrapper around std::chrono
    */
    std::chrono::system_clock::time_point timePoint;
    

    // Contructors and error handling
    TimeStamp() noexcept {timePoint = std::chrono::system_clock::now();}
    TimeStamp(const std::chrono::system_clock::time_point& tp) : timePoint(tp) {}
    TimeStamp(int hour, int min, int sec, int day, int month, int year) {
      /*
        Create a time stamp from the given date and time
        after making sure that the date is valid.
      */
      // Determine date
      std::chrono::year_month_day ymd{
        std::chrono::year(year),
        std::chrono::month(month),
        std::chrono::day(day)
      };
      if (!ymd.ok())
        throw std::logic_error("Invalid date: " + i2s(day) + "-" + i2s(month) + "-" + i2s(year));
      // Determine time
      if ((hour >= 24 || hour < 0) || (min >= 60 || min < 0) || (sec >= 60 || sec < 0))
        throw std::logic_error("Invalid time: " + i2s(hour) + ":" + i2s(min) + ":" + i2s(sec));
      std::chrono::hh_mm_ss hms{
        std::chrono::hours(hour) +
        std::chrono::minutes(min) +
        std::chrono::seconds(sec)
      };
      // Combine date and time into a time point
      timePoint = std::chrono::system_clock::time_point(
        std::chrono::sys_days(ymd).time_since_epoch() + hms.to_duration()
      );
    }


    str_t as_str() const noexcept {
      /*
        Convert the time point to (almost) ISO 8601
        in format HH:MM:SS DD-MM-YYYY)..
      */
      std::time_t time = std::chrono::system_clock::to_time_t(timePoint);
      return (std::ostringstream() << std::put_time(std::gmtime(&time), "%H:%M:%S %d-%m-%Y")).str();
    }
    size_t year() const noexcept {
      auto ymd = std::chrono::year_month_day(std::chrono::floor<std::chrono::days>(timePoint));
      return size_t(int(ymd.year()));
    }
    size_t month() const noexcept {
      auto ymd = std::chrono::year_month_day(std::chrono::floor<std::chrono::days>(timePoint));
      return size_t(unsigned(ymd.month()));
    }
    size_t day() const noexcept {
      auto ymd = std::chrono::year_month_day(std::chrono::floor<std::chrono::days>(timePoint));
      return size_t(unsigned(ymd.day()));
    }
    size_t hour() const noexcept {
      auto day_point = std::chrono::floor<std::chrono::days>(timePoint);
      auto time_since_midnight = timePoint - day_point;
      auto hms = std::chrono::hh_mm_ss(time_since_midnight);
      return size_t(hms.hours().count());
    }
    size_t minute() const noexcept {
      auto day_point = std::chrono::floor<std::chrono::days>(timePoint);
      auto time_since_midnight = timePoint - day_point;
      auto hms = std::chrono::hh_mm_ss(time_since_midnight);
      return size_t(hms.minutes().count());
    }
    size_t second() const noexcept {
      auto day_point = std::chrono::floor<std::chrono::days>(timePoint);
      auto time_since_midnight = timePoint - day_point;
      auto hms = std::chrono::hh_mm_ss(time_since_midnight);
      return size_t(hms.seconds().count());
    }
  };



  inline constexpr str_t Bold = "\033[1m";
  inline constexpr str_t Underline = "\033[4m";
  inline constexpr str_t Italic = "\033[3m";
  inline constexpr str_t Reverse = "\033[7m";
  inline constexpr str_t Hidden = "\033[8m";
  inline constexpr str_t Black = "\033[30m";
  inline constexpr str_t Red = "\033[31m";
  inline constexpr str_t Green = "\033[32m";
  inline constexpr str_t Yellow = "\033[33m";
  inline constexpr str_t Blue = "\033[34m";
  inline constexpr str_t Magenta = "\033[35m";
  inline constexpr str_t Cyan = "\033[36m";
  inline constexpr str_t White = "\033[37m";
  inline constexpr str_t Reset = "\033[0m";



  class Benchmark { public:
    /*
      Measures the time taken by a function or a block of code.
      Example:
        cslib::Benchmark benchmark;
        // Do something
        std::cout << "Time taken: " << benchmark.elapsed_ms() << " ms\n";
    */
    std::chrono::high_resolution_clock::time_point startTime;
    Benchmark() noexcept {
      startTime = std::chrono::high_resolution_clock::now();
    }
    void reset() noexcept {
      startTime = std::chrono::high_resolution_clock::now();
    }
    double elapsed_ns() noexcept {
      return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::high_resolution_clock::now() - startTime).count();
    }
    double elapsed_ms() noexcept {
      return elapsed_ns() / 1'000'000.0f; // Convert nanoseconds to milliseconds
    }
    double elapsed_us() noexcept {
      return elapsed_ns() / 1'000.0f; // Convert nanoseconds to microseconds
    }
  };



  std::expected<str_t, int> get(str_t url, str_t params = "-fsSL") noexcept {
    /*
      Download the content of the given URL using wget
      and return it as a string. If the download fails,
      an error code will be returned.
      Note:
        This function requires curl to be installed
      Important note:
        Just like the sh_call function itself, this
        function is VERY injection prone. No direct
        user input recommended
    */
    return sh_call("curl " + params + " " + url); 
  }



  template <Number To = int, Number From>
  inline constexpr To to_number(const From& number) {
    /*
      Gives an additional layer of safety when
      converting numbers with different sizes.
      For example when passing the size of a
      container (size_t) to a function that
      expects an int.
    */
    static_assert(!std::is_same_v<From, To>, "Conversion between same types is not necessary");
    if (number < std::numeric_limits<To>::lowest() || number > std::numeric_limits<To>::max())
      throw std::invalid_argument("Number " + i2s(number) + " is higher/lower than " + i2s(std::numeric_limits<To>::lowest()) + "/" + i2s(std::numeric_limits<To>::max()) + ")");
    return To(number);
  }



  template <typename F, typename... Args>
  requires (std::is_invocable_v<F, Args...>)
  [[nodiscard]] std::future<std::invoke_result_t<F, Args...>> do_in_parallel(F&& f, Args&&... args) {
    /*
      Note:
        If the result is discarded or not stored in a l
        variable, the calling line in thread will block
        until do_in_parallel is done.
        Bad Example:
          do_in_parallel([] {while (true) {}}) // std::future wants to destruct right here
          // Never reached because std::future can't destruct while async function is running
        Good example:
          {
            [[maybe_unused]] std::future<void> f = do_in_parallel(find_and_delete_file, "\**", "badfile.txt");
            std::cout << "While we wait, tell me more about yourself!"
            // ...
          } // Only when going out of scope, destructor of `f` might block if function isn't done until it is
    */
    return std::async(std::launch::async, std::forward<F>(f), std::forward<Args>(args)...);
  }



  inline constexpr bool between(auto&& val, auto&& atLeast, auto&& atMost) noexcept {
    // Inclusive to allow 0 in unsigned types
    if (atLeast > atMost)
      std::swap(atLeast, atMost);
    return val >= atLeast && val <= atMost;
  }



  str_t common_prefix(const std::vector<str_t>& strs) noexcept { // TODO make more readable
    if (strs.empty())
      return "";
    strv_t prefix(strs.at(0));
    for (size_t i = 1; i < strs.size(); ++i) {
      const strv_t current(strs.at(i));
      size_t j = 0;
      for (; j < prefix.size() && j < current.size(); ++j) {
        if (prefix.at(j) != current.at(j))
        break;
      }
      prefix = prefix.substr(0, j);
      if (prefix.empty())
        break;
    }
    return str_t(prefix);
  }

  str_t common_suffix(const std::vector<str_t>& strs) noexcept { // TODO make more readable
    if (strs.empty())
      return "";
    std::string_view suffix(strs.at(0));
    for (size_t i = 1; i < strs.size(); ++i) {
      const std::string_view current(strs.at(i));
      size_t j = 0;
      while (j < suffix.size() && j < current.size() && suffix.at(suffix.size() - 1 - j) == current.at(current.size() - 1 - j))
        ++j;
      suffix = suffix.substr(suffix.size() - j, j);
      if (suffix.empty())
    break;
    }
    return str_t(suffix);
  }



  str_t wsv2s(std::wstring_view wstring) noexcept {
    if (wstring.data() == nullptr)
      return "";
    return std::filesystem::path(wstring).string();
  }



  str_t scramble_name() noexcept {
    std::ostringstream randomName;
    for ([[maybe_unused]] int _ : range(128)) // Making sure the name is long enough to avoid collisions
      switch (roll_dice(0, 2)) {
        case 0: randomName << char(roll_dice('A', 'Z')); break; // Uppercase letter
        case 1: randomName << char(roll_dice('a', 'z')); break; // Lowercase letter
        case 2: randomName << char(roll_dice('0', '9')); break; // Digit
        default: randomName << '?'; // Should never happen
      }
    return randomName.str();
  }



  MACRO PATH_SEP = char(stdfs::path::preferred_separator);
  class Folder;
  class Road { public:
    /*
      Abstract base class for filesystem entries.
      Represents a path in the filesystem and provides
      methods to manage it. Think of it as a pointer
      for stuff on disk.
      Note:
        Copying/Moving/changing the object won't change
        the represented entry on the disk.
      Example:
        (int*)0x123 -> 42 those 4 bytes on stack/heap/seg/reg/...
        (Road)"/ex.txt" -> the actual file on disk
    */
    stdfs::path isAt; // Covers move and copy semantics
    const stdfs::file_type type = stdfs::file_type::none;

    // Path management
    str_t str() const noexcept { return isAt.string(); }
    str_t name() const noexcept { return isAt.filename().string(); }
    stdfs::file_type real_type() const {
      return stdfs::status(isAt).type();
    }
    std::chrono::system_clock::time_point last_modified() const {
      auto ftime = stdfs::last_write_time(isAt);
      return std::chrono::time_point_cast<std::chrono::system_clock::duration>(ftime - stdfs::file_time_type::clock::now() + std::chrono::system_clock::now());
    }
    std::vector<Folder> parents() const noexcept;

    bool operator==(const Road& other) const noexcept { return stdfs::equivalent(isAt, other.isAt) && type == other.type; }
    bool operator!=(const Road& other) const noexcept { return !(*this == other); }
    bool operator==(const stdfs::path& other) const noexcept { return stdfs::equivalent(isAt, other); }
    bool operator!=(const stdfs::path& other) const noexcept { return !(*this == other); }
    bool operator==(stdfs::file_type fileType) const noexcept { return type == fileType; }
    bool operator!=(stdfs::file_type fileType) const noexcept { return type != fileType; }
    bool operator<(const Road& other) const noexcept { return isAt < other.isAt; }
    bool operator<(const stdfs::path& other) const noexcept { return isAt < other; }
    bool operator<=(const Road& other) const noexcept { return isAt <= other.isAt; }
    bool operator<=(const stdfs::path& other) const noexcept { return isAt <= other; }
    bool operator>(const Road& other) const noexcept { return isAt > other.isAt; }
    bool operator>(const stdfs::path& other) const noexcept { return isAt > other; }
    bool operator>=(const Road& other) const noexcept { return isAt >= other.isAt; }
    bool operator>=(const stdfs::path& other) const noexcept { return isAt >= other; }
    // Implicitly converts wide (c-)strings to stdfs::path 

    // Transform into stl
    operator stdfs::path() const noexcept { return isAt; }
    operator stdfs::path&() noexcept { return isAt; }
    operator const stdfs::path&() const noexcept { return isAt; }
    operator stdfs::path*() noexcept { return &isAt; }
    operator stdfs::path*() const noexcept { return const_cast<stdfs::path*>(&isAt); } // casted immutable
    friend std::ostream& operator<<(std::ostream& out, const Road& entry) noexcept {
      return out << '\'' << entry.str() << '\'';
    }

    void rename(strv_t newName) {
      stdfs::path newPath = isAt.parent_path() / newName;
      stdfs::rename(isAt, newPath);
      isAt = newPath;
    }

    // Constructors and factory methods
    static Road factory(stdfs::path where);
    protected:
      Road() = default;
      Road(const stdfs::path& where, stdfs::file_type expectType = stdfs::file_type::none) : isAt(stdfs::canonical(where)), type(real_type()) {
        if (expectType != stdfs::file_type::none && real_type() != expectType)
          throw std::invalid_argument("Path '" + str() + "' is of unexpected type");
      }
  };



  class Folder : public Road { public:
    /*
      Child class of Path that represents a folder.
      Example:
        Folder folder("/gitstuff/cslib");
        if (folder.has(Road("cslib.h++")))
          std::cout << "Folder contains the file\n";
    */
    Folder() = default;
    Folder(const stdfs::path& where, bool createIfNotExists = false) : Road([where, createIfNotExists] {
      if (createIfNotExists && !stdfs::exists(where))
        stdfs::create_directories(where);
      if (!stdfs::is_directory(where) && stdfs::exists(where))
        throw std::invalid_argument("Path '" + where.string() + "' is not a directory");
      return where;
    }(), stdfs::file_type::directory) {}

    stdfs::path operator/(const stdfs::path& other) const noexcept {
      return this->isAt / other;
    }

    std::vector<Road> list() const {
      std::vector<Road> result;
      for (const stdfs::directory_entry& entry : stdfs::directory_iterator(isAt))
        result.emplace_back(Road::factory(entry.path()));
      return result;
    }

    std::optional<Road> find(strv_t name) const {
      /*
        Check if the folder contains a file or folder with
        the given relative path. If it does, return the
        corresponding Road object.
      */
      if (name.empty())
        throw std::invalid_argument("Name is empty");
      if (name.find('\\') != str_t::npos || name.find('/') != str_t::npos)
        throw std::invalid_argument("Name '" + sv2s(name) + "' contains path separators");
      if (stdfs::exists(isAt / name))
        return Road::factory(isAt / name);
      else
        return std::nullopt;
    }


    void move_self_into(Folder parentDict) {
      /*
        Important note:
          Upon moving, subfolder and file objects will still
          point to the old location.
      */
      if (stdfs::exists(parentDict / name()))
        throw std::invalid_argument("Path '" + isAt.string() + "' already exists in folder '" + parentDict.str() + "'");
      stdfs::rename(isAt, parentDict / name());
      isAt = parentDict / name();
    }


    Folder copy_self_into(Folder parentDict) const {
      if (stdfs::exists(parentDict / name()))
        throw std::invalid_argument("Path '" + str() + "' already exists in folder '" + parentDict.str() + "'");
      stdfs::copy(isAt, parentDict / name(), stdfs::copy_options::recursive);
      return Folder(parentDict / name());
    }


    void copy_content_into(Folder otherDir, stdfs::copy_options options) const noexcept {
      /*
        Copying self with custom options for extra
        control
      */
      stdfs::copy(isAt, otherDir, options);
    }
  };



  std::vector<Folder> Road::parents() const noexcept {
    /*
      Get all parent folders of this entry.
      Note:
        The root folder is not included.
    */
    std::vector<Folder> result;
    stdfs::path currentPath = isAt.parent_path();
    while (currentPath.has_parent_path()) {
      result.emplace_back(currentPath);
      currentPath = currentPath.parent_path();
    }
    return result;
  }



  class File : public Road { public:
    /*
      Child class of RouteToFile that represents a file.
      Example:
        File file("/root/story.txt");
        str_t content = file.read_text();
        // content = "Around 50 years ago, a group of people..."
    */
    File() = default;
    File(stdfs::path where, bool createIfNotExists = false) : Road([where, createIfNotExists] {
      if (createIfNotExists && !stdfs::exists(where))
        std::ofstream(where) << ""; // TODO: Replace with do_io to enable exceptions
      if (!stdfs::is_regular_file(where) && stdfs::exists(where))
        throw std::invalid_argument("Path '" + where.string() + "' is not a regular file");
      return where;
    }()) {}


    str_t read_text() const {
      std::ifstream file(isAt, std::ios::in);
      std::vector<char> data = read_data(file);
      return str_t(data.begin(), data.end());
    }
    void edit_text(const str_t& newText) const {
      std::ofstream file(isAt, std::ios::out | std::ios::trunc);
      std::istringstream streamedData(newText);
      return do_io(streamedData, file);
    }


    str_t extension() const noexcept {return isAt.extension().string();}
    size_t size() const noexcept {return stdfs::file_size(isAt);}


    void move_self_into(Folder newLocation) {
      if (stdfs::exists(newLocation / name()))
        throw std::invalid_argument("File '" + name() + "' already exists in folder '" + newLocation.str() + "'");
      stdfs::rename(isAt, newLocation / name());
      isAt = newLocation / name(); // Update the path
    }


    File copy_self_into(Folder newLocation, stdfs::copy_options options = stdfs::copy_options::none) const {
      /*
        Copying self with custom options for extra
        control
      */
      stdfs::copy_file(isAt, newLocation / name(), options);
      if (!stdfs::exists(newLocation / name()))
        throw std::runtime_error("Failed to copy file to '" + (newLocation / name()).string() + "'");
      return File(newLocation / name());
    }
  };



  class Symlink final : public Road { public:
    /*
      Child class of Road that represents a symbolic link.
      Example:
        Symlink link("/path/to/symlink");
        std::cout << "Symlink points to: " << link.target().str() << '\n';
    */
    Symlink() = default;
    Symlink(const stdfs::path& where, bool createIfNotExists = false) : Road([where, createIfNotExists] {
      if (createIfNotExists && !stdfs::exists(where))
        stdfs::create_symlink(stdfs::path(), where); // Create a dangling symlink
      if (!stdfs::is_symlink(where) && stdfs::exists(where))
        throw std::invalid_argument("Path '" + where.string() + "' is not a symbolic link");
      return where;
    }(), stdfs::file_type::symlink) {}

    Road target() const {
      /*
        Get the target of the symbolic link.
      */
      return Road::factory(stdfs::read_symlink(isAt));
    }
    void point_to(const Road& newTarget) {
      stdfs::remove(isAt);
      stdfs::create_symlink(newTarget.isAt, isAt);
    }
  };
  


  // Useless file types
  class BlockDevice final : public Road { public: BlockDevice(const stdfs::path& where) : Road(where, stdfs::file_type::block) {} };
  class CharacterDevice final : public Road { public: CharacterDevice(const stdfs::path& where) : Road(where, stdfs::file_type::character) {} };
  class Fifo final : public Road { public: Fifo(const stdfs::path& where) : Road(where, stdfs::file_type::fifo) {} };
  class Socket final : public Road { public: Socket(const stdfs::path& where) : Road(where, stdfs::file_type::socket) {} };



  Road Road::factory(stdfs::path where) {
    /*
      Factory method to create the appropriate
      Road subclass based on the file type.
    */
    switch (stdfs::status(where).type()) {
      case stdfs::file_type::directory: return Folder(where);
      case stdfs::file_type::regular: return File(where);
      case stdfs::file_type::symlink: return Symlink(where);
      case stdfs::file_type::block: return BlockDevice(where);
      case stdfs::file_type::character: return CharacterDevice(where);
      case stdfs::file_type::fifo: return Fifo(where);
      case stdfs::file_type::socket: return Socket(where);
      default:
        throw std::invalid_argument("Path '" + where.string() + "' is of unknown or unsupported type");
    }
  }



  class TempFile final : public File { public:
    /*
      Create a temporary file with a random name in the system's
      temporary directory.
    */
    TempFile() : File(stdfs::temp_directory_path() / ("cslibTempFile_" + scramble_name() + ".tmp"), true) {}
    ~TempFile() noexcept {
      if (stdfs::exists(isAt))
        stdfs::remove(isAt);
    }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
  };

  class TempFolder final : public Folder { public:
    /*
      Create a temporary folder with a random name in the system's
      temporary directory.
      Note:
        Destructor also takes all entries in the folder
        into account and deletes them.
    */
    TempFolder() : Folder(stdfs::temp_directory_path() / ("cslibTempFolder_" + scramble_name()), true) {}
    ~TempFolder() noexcept {
      if (stdfs::exists(isAt))
        stdfs::remove_all(isAt);
    }
    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;
  };
} // namespace cslib