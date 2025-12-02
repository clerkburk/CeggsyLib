// LICENSE: ☝️🤓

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
  concept Streamable = requires(T a, std::ostream& os) {
    { os << a } -> std::same_as<std::ostream&>;
  };
  template <typename C, typename K = typename C::value_type>
  concept Iterable = requires(C c) {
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
  std::future<std::expected<str_t, int>> sh_call_async(strv_t command) noexcept {
    /*
      Asynchronous version of sh_call
    */
    return std::async(std::launch::async, sh_call, command);
  }



  inline constexpr bool contains(const auto& lookIn, const auto& lookFor) {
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
  inline constexpr bool have_common(const auto& cont1, const auto& cont2) {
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



  template <typename T>
  [[nodiscard]] T fake_return(strv_t errMsg = "Reached supposedly unreachable code in cslib::fake_return") {
    /*
      Keep the compiler shut up about missing return
      in a function that doesn't return or returns
      in a different way which the compiler can't
      detect.
      Note:
        This function should never be reached.
    */
    throw std::logic_error(errMsg.data());
    std::unreachable(); // Silence compiler
  }



  template <Number T>
  std::vector<T> range(T from, T to, T step = 1) {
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
    TimeStamp(std::chrono::system_clock::time_point tp) : timePoint(tp) {}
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



  template <typename T>
  requires (std::is_integral_v<T> || std::is_floating_point_v<T>)
  inline constexpr T highest_value_of() noexcept {
    /*
      Get the highest possible value that
      the type T can represent.
    */
    return std::numeric_limits<T>::max();
  }
  template <typename T>
  requires (std::is_integral_v<T> || std::is_floating_point_v<T>)
  inline constexpr T lowest_value_of() noexcept {
    /*
      Get the lowest possible value that
      the type T can represent.
    */
    return std::numeric_limits<T>::lowest();
  }



  template <typename To = int, typename From>
  requires (std::is_arithmetic_v<From> && std::is_arithmetic_v<To>)
  inline constexpr To to_number(const From& number) {
    /*
      Gives an additional layer of safety when
      converting numbers with different sizes.
      For example when passing the size of a
      container (size_t) to a function that
      expects an int.
    */
    static_assert(!std::is_same_v<From, To>, "Conversion between same types is not necessary");
    if (number < lowest_value_of<To>() || number > highest_value_of<To>())
      throw std::invalid_argument("Number " + i2s(number) + " is higher/lower than " + i2s(lowest_value_of<To>()) + "/" + i2s(highest_value_of<To>()));
    return To(number);
  }



  template <typename F, typename... Args>
  requires (std::is_invocable_v<F, Args...>)
  [[nodiscard]] std::future<std::invoke_result_t<F, Args...>> do_in_parallel(F&& f, Args&&... args) {
    /*
      Note:
        If the result is discarded or not stored in a l
        variable, the calling line in thread will block
        until do_in_parallel is done. This is the exact
        opposite of async calls.
        Bad Example:
          do_in_parallel([] {while (true) {}} // std::future wants to destruct right here
          // Never reached because std::future can't destruct while async function is running
        Good example:
          {
            [[maybe_unused]] std::future<void> _ = do_in_parallel(find_and_delete_file, "\**", "badfile.txt");
            std::cout << "While we wait, tell me more about yourself!"
            // ...
          } // Only when going out of scope, destructor of _ might block if function isn't done
    */
    return std::async(std::launch::async, std::forward<F>(f), std::forward<Args>(args)...);
  }



  inline constexpr bool between(auto&& val, auto&& atLeast, auto&& atMost) noexcept {
    // Inclusive to allow 0 in unsigned types
    if (atLeast > atMost)
      std::swap(atLeast, atMost);
    return val >= atLeast && val <= atMost;
  }



  str_t common_prefix(std::vector<str_t> strs) noexcept { // TODO make more readable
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

  str_t common_suffix(std::vector<str_t> strs) noexcept { // TODO make more readable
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



  inline constexpr char PATH_SEP = std::filesystem::path::preferred_separator;

  enum class RoadT {
    UNDEFINED = 'U',
    FILE = 'F',
    FOLDER = 'D',
    BLOCK_DEVICE = 'B',
    CHAR_DEVICE = 'C',
    SYMLINK = 'S',
    FIFO = 'I',
    SOCKET = 'K'
  };

  RoadT to_RoadT(stdfs::path path) {
    /*
      Convert a std::filesystem::path to a RoadT enum
      value.
    */
    if (!stdfs::exists(path))
        throw std::logic_error("Path does not exist: " + path.string());
    if (stdfs::is_regular_file(path))
      return RoadT::FILE;
    else if (stdfs::is_directory(path))
      return RoadT::FOLDER;
    else if (stdfs::is_block_file(path))
      return RoadT::BLOCK_DEVICE;
    else if (stdfs::is_character_file(path))
      return RoadT::CHAR_DEVICE;
    else if (stdfs::is_symlink(path))
      return RoadT::SYMLINK;
    else if (stdfs::is_fifo(path))
      return RoadT::FIFO;
    else if (stdfs::is_socket(path))
      return RoadT::SOCKET;
    throw std::logic_error("Unknown file type for path: " + path.string());
  }
  RoadT to_RoadT(stdfs::file_status status) {
    /*
      Convert a std::filesystem::file_status to a RoadT
      enum value.
    */
    switch (status.type()) {
      case stdfs::file_type::regular:
        return RoadT::FILE;
      case stdfs::file_type::directory:
        return RoadT::FOLDER;
      case stdfs::file_type::block:
        return RoadT::BLOCK_DEVICE;
      case stdfs::file_type::character:
        return RoadT::CHAR_DEVICE;
      case stdfs::file_type::symlink:
        return RoadT::SYMLINK;
      case stdfs::file_type::fifo:
        return RoadT::FIFO;
      case stdfs::file_type::socket:
        return RoadT::SOCKET;
      default:
        throw std::logic_error("Unknown file type in file_status");
    }
  }
  
  class Folder; // Forward declaration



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
    static constexpr RoadT type = RoadT::UNDEFINED;

    /*
      Abstract class shouldn't be instantiated but
      you can do it anyway if you want to handle a
      files regardless of type
    */
    Road(stdfs::path lookFor, RoadT expectedType = RoadT::UNDEFINED) {
      isAt = std::filesystem::weakly_canonical(lookFor);
      if (expectedType != RoadT::UNDEFINED && real_type() != expectedType)
        throw std::logic_error("Expected type " + c2s(char(expectedType)) + " but got " + c2s(char(real_type())) + " for path: " + str());
    }
  
    // Query methods
    RoadT real_type() const {
      return to_RoadT(isAt);
    }
    bool exists() const noexcept {
      return stdfs::exists(isAt);
    }
    std::chrono::file_clock::time_point last_modified() const {
      return stdfs::last_write_time(isAt);
    }

    // Path methods
    size_t depth() const noexcept {
      return separate(isAt.string(), c2s(PATH_SEP)).size() - 1;
    }
    std::vector<Folder> parents() const noexcept; // Folder constructor not yet defined
    str_t str() const noexcept {
      return isAt.string();
    }
    str_t name() const noexcept {
      return isAt.filename().string();
    }

    // Positional methods (abstract)
    virtual void remove() = 0;
    virtual void move(Folder dest) = 0;
    virtual Road copy(Folder dest) const = 0;
    virtual void rename(strv_t newName) = 0;

    // Operator overloads
    bool operator==(stdfs::path other) const noexcept { return stdfs::equivalent(isAt, other); }
    bool operator!=(stdfs::path other) const noexcept { return !(*this == other); }
    bool operator==(RoadT shouldTyoe) const noexcept { return real_type() == shouldTyoe && type == shouldTyoe; }
    bool operator!=(RoadT shouldTyoe) const noexcept { return !(*this == shouldTyoe); }
  };
} // namespace cslib