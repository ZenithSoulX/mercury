#include "replay/lobster_parser.hpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <limits>
#include <climits>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace mercury {
    namespace {
        constexpr std::array<std::uint64_t, 10> kPow10{
            1ULL,
            10ULL,
            100ULL,
            1'000ULL,
            10'000ULL,
            100'000ULL,
            1'000'000ULL,
            10'000'000ULL,
            100'000'000ULL,
            1'000'000'000ULL,
        };

        inline bool parse_u64_range(const char* p, const char* end, std::uint64_t& out) noexcept {
            if (p >= end) return false;
            std::uint64_t val = 0;
            while (p < end) {
                const unsigned digit = static_cast<unsigned>(static_cast<unsigned char>(*p) - '0');
                if (digit > 9U) return false;
                if (val > (UINT64_MAX - digit) / 10ULL) return false;
                val = val * 10ULL + digit;
                ++p;
            }
            out = val;
            return true;
        }

        inline bool parse_int_range(const char* p, const char* end, int& out) noexcept {
            if (p >= end) return false;
            bool neg = false;
            if (*p == '-') {
                neg = true;
                ++p;
            } else if (*p == '+') {
                ++p;
            }
            if (p >= end) return false;

            std::uint64_t val = 0;
            while (p < end) {
                const unsigned digit = static_cast<unsigned>(static_cast<unsigned char>(*p) - '0');
                if (digit > 9U) return false;
                if (val > (UINT64_MAX - digit) / 10ULL) return false;
                val = val * 10ULL + digit;
                ++p;
            }

            if (!neg) {
                if (val > static_cast<std::uint64_t>(INT_MAX)) return false;
                out = static_cast<int>(val);
            } else {
                constexpr std::uint64_t kMinAbs = static_cast<std::uint64_t>(INT_MAX) + 1ULL;
                if (val > kMinAbs) return false;
                out = (val == kMinAbs) ? INT_MIN : -static_cast<int>(val);
            }
            return true;
        }

        inline std::string_view take_field(const char*& cur, const char* end, char delim) noexcept {
            const char* start = cur;
            const void* found = std::memchr(start, delim, static_cast<std::size_t>(end - start));
            if (found == nullptr) {
                cur = end;
                return std::string_view(start, static_cast<std::size_t>(end - start));
            }
            const char* sep = static_cast<const char*>(found);
            cur = sep + 1;
            return std::string_view(start, static_cast<std::size_t>(sep - start));
        }

        inline bool parse_timestamp_ns(std::string_view field, std::uint64_t& out_ns) noexcept {
            if (field.empty()) return false;
            const char* p = field.data();
            const char* end = p + field.size();
            const void* dot_ptr = std::memchr(p, '.', static_cast<std::size_t>(end - p));

            std::uint64_t secs = 0;
            std::uint64_t nanos = 0;
            if (dot_ptr == nullptr) {
                if (!parse_u64_range(p, end, secs)) return false;
            } else {
                const char* dot = static_cast<const char*>(dot_ptr);
                if (!parse_u64_range(p, dot, secs)) return false;
                const char* frac_start = dot + 1;
                const std::size_t frac_len = static_cast<std::size_t>(end - frac_start);
                if (frac_len > 0) {
                    const std::size_t take = (frac_len > 9) ? 9 : frac_len;
                    std::uint64_t raw = 0;
                    if (!parse_u64_range(frac_start, frac_start + take, raw)) return false;
                    nanos = raw * kPow10[9 - take];
                }
            }
            out_ns = secs * kPow10[9] + nanos;
            return true;
        }
    } 

    LobsterParser::LobsterParser(const std::string& path) {
        fd_ = ::open(path.c_str(), O_RDONLY);
        if(fd_ < 0) return;

        struct stat st {};
        if(::fstat(fd_, &st) != 0 || st.st_size < 0){
            ::close(fd_);
            fd_ = -1;
            return;
        }

        mapped_size_ = static_cast<std::size_t>(st.st_size);
        if(mapped_size_ == 0){
            valid_ = true;
            return;
        }

        void* addr = ::mmap(nullptr, mapped_size_, PROT_READ, MAP_PRIVATE, fd_, 0);
        if(addr == MAP_FAILED){
            ::close(fd_);
            fd_ = -1;
            mapped_size_ = 0;
            return;
        }

    #ifdef MADV_SEQUENTIAL 
        ::madvise(addr, mapped_size_, MADV_SEQUENTIAL);
    #endif

        mapped_ = static_cast<const char*>(addr);
        curr_ = mapped_;
        end_ = mapped_ + mapped_size_;
        valid_ = true;
    }

    LobsterParser::~LobsterParser(){
        if(mapped_ != nullptr && mapped_size_ > 0){
            ::munmap(const_cast<char*>(mapped_), mapped_size_);
        }
        if(fd_ >= 0){
            ::close(fd_);
        }
    }

    bool LobsterParser::good() const noexcept {
        return valid_;
    }

    std::optional<LobsterMessage> LobsterParser::next() {
        if (!valid_ || curr_ >= end_) {
            return std::nullopt;
        }

        const char* line_start = curr_;
        const void* nl = std::memchr(line_start, '\n', static_cast<std::size_t>(end_ - line_start));
        const char* nl_ptr = static_cast<const char*>(nl);
        const char* line_end = (nl != nullptr) ? static_cast<const char*>(nl) : end_;
        curr_ = (nl != nullptr) ? (nl_ptr + 1) : end_;
        if (line_start < line_end && line_end[-1] == '\r') {
            --line_end;
        }

        const char* field_curr = line_start;
        const std::string_view time_field = take_field(field_curr, line_end, ',');
        const std::string_view type_field = take_field(field_curr, line_end, ',');
        const std::string_view id_field = take_field(field_curr, line_end, ',');
        const std::string_view size_field = take_field(field_curr, line_end, ',');
        const std::string_view price_field = take_field(field_curr, line_end, ',');
        const std::string_view direction_field = take_field(field_curr, line_end, ',');

        LobsterMessage message{};
        if (!parse_timestamp_ns(time_field, message.timestamp)) {
            return std::nullopt;
        }

        int type = 0;
        if (!parse_int_range(type_field.data(), type_field.data() + type_field.size(), type)) {
            return std::nullopt;
        }
        assert((type == 1 || type == 2 || type == 3 || type == 4 || type == 5 || type == 7) &&
            "Invalid LobsterEventType");
        message.event_type = static_cast<LobsterEventType>(type);

        std::uint64_t order_id = 0;
        std::uint64_t size = 0;
        std::uint64_t price = 0;
        int direction = 0;
        if (!parse_u64_range(id_field.data(), id_field.data() + id_field.size(), order_id) ||
            !parse_u64_range(size_field.data(), size_field.data() + size_field.size(), size) ||
            !parse_u64_range(price_field.data(), price_field.data() + price_field.size(), price) ||
            !parse_int_range(direction_field.data(), direction_field.data() + direction_field.size(), direction)) {
            return std::nullopt;
        }

        message.order_id = order_id;
        message.size = size;
        message.price = price;
        message.direction = direction;
        return message;
    }
} 