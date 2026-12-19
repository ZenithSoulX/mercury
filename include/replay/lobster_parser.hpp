#pragma once
#include <fstream>
#include <string>
#include <optional>
#include "lobster_message.hpp"

namespace mercury {
    class LobsterParser {
        public :
            explicit LobsterParser(const std::string& path);
            ~LobsterParser();
            LobsterParser(const LobsterParser&) = delete;
            LobsterParser& operator=(const LobsterParser&) = delete;

            [[nodiscard]] bool good() const noexcept;
            [[nodiscard]] std::optional<LobsterMessage> next();
        
        private :
            int fd_ = -1;
            const char* mapped_ = nullptr;
            std::size_t mapped_size_ = 0;
            const char* curr_ = nullptr;
            const char* end_ = nullptr; 
            bool valid_ = false;
    };
}