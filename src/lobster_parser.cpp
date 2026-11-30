#include "replay/lobster_parser.hpp"
#include <cstdint>
#include <cassert>
#include <string_view>
#include <array>
#include <charconv>
#include <system_error>

namespace mercury {
    namespace {
        [[nodiscard]] constexpr std::uint64_t pow10_u64(std::size_t exp) noexcept {
            constexpr std::array<std::uint64_t, 10> Pow10{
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
            return (exp < Pow10.size()) ? Pow10[exp] : 1ULL;
        }

        [[nodiscard]] std::string_view next_field(std::string_view& remaining) noexcept {
            const std::size_t comma_pos = remaining.find(',');
            if(comma_pos == std::string_view::npos){
                const std::string_view field = remaining;
                remaining = {};
                return field;
            }
            const std::string_view field = remaining.substr(0, comma_pos);
            remaining.remove_prefix(comma_pos + 1);
            return field;
        }

        template<typename intT> 
        [[nodiscard]] bool parse_int(std::string_view sv, intT& value) noexcept {
            if(sv.empty()) return false;
            const char* const begin = sv.data();
            const char* const end = begin + sv.size();
            const auto [ptr, ec] = std::from_chars(begin, end, value);
            return ec == std::errc{} && ptr == end;
        }

        [[nodiscard]] bool parse_nanos(std::string_view dec_view, std::uint64_t& output_nanos) noexcept {
            if(dec_view.empty()){
                output_nanos = 0;
                return true;
            }
            const std::string_view digits = (dec_view.size() > 9) ? dec_view.substr(0,9) : dec_view;
            std::uint64_t raw = 0;
            if(!parse_int(digits, raw)) return false;
            output_nanos = raw*pow10_u64(9 - digits.size());
            return true;
        }
    }
    LobsterParser::LobsterParser(const std::string& path) : file_(path) {}

    bool LobsterParser::good() const noexcept {
        return file_.good();
    }

    std::optional<LobsterMessage> LobsterParser::next(){
        if(!std::getline(file_,line_buffer_)){
            return std::nullopt;
        }

        std::string_view remaining = line_buffer_;
        if(!remaining.empty() && remaining.back() == '\r'){
            remaining.remove_suffix(1);
        }

        const std::string_view time_field = next_field(remaining);
        const std::string_view type_field = next_field(remaining);
        const std::string_view id_field = next_field(remaining);
        const std::string_view size_field = next_field(remaining);
        const std::string_view price_field = next_field(remaining);
        const std::string_view direction_field = next_field(remaining);

        // Splitting timestamp int 2 parts : int_view and dec_view
        const std::size_t dot_pos = time_field.find('.');
        std::string_view int_view = (dot_pos == std::string_view::npos) ? time_field : time_field.substr(0, dot_pos);
        std::string_view dec_view = (dot_pos == std::string_view::npos) ? std::string_view{} : time_field.substr(dot_pos + 1);

        LobsterMessage message{};
        std::uint64_t secs = 0;
        std::uint64_t nanos = 0;
        if(!parse_int(int_view, secs) || !parse_nanos(dec_view, nanos)){
            return std::nullopt;
        }
        message.timestamp = secs*pow10_u64(9) + nanos;

        int type = 0;
        if(!parse_int(type_field, type)) return std::nullopt;
        assert((type == 1 || type == 2 || type == 3 || type == 4 || type == 5 || type == 7) && "Invalid LobsterEventType");
        message.event_type = static_cast<LobsterEventType>(type);

        if(!parse_int(id_field, message.order_id) || !parse_int(size_field, message.size) || !parse_int(price_field, message.price) || !parse_int(direction_field, message.direction)){
            return std::nullopt;
        }
        
        return message;
    }
}