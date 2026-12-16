#pragma once
#include "domain/order.hpp"
#include <cassert>
#include <cstddef>
#include <vector>
#include <cstdint>


namespace mercury{
    class FlatOrderMap{
        public: 
            enum class SlotState : std::uint8_t{
                Empty = 0,
                Occupied = 1,
                Tombstone = 2
            };

            struct Slot{
                std::uint64_t raw_id = 0;
                Order* order = nullptr;
                SlotState state = SlotState::Empty;
            };

            explicit FlatOrderMap(std::size_t initial_capacity = 65536) : slots_(nextPowerOf2(initial_capacity)), mask_(slots_.size() - 1) {}

            [[nodiscard]] Order* find(OrderID id) const noexcept {
                const std::uint64_t key = id.get();
                std::size_t idx = hash64(key) & mask_;
                while(true){
                    const Slot& s = slots_[idx];
                    if(s.state == SlotState::Empty){
                        return nullptr;
                    }
                    if(s.state == SlotState::Occupied && s.raw_id == key){
                        return s.order;
                    }
                    idx = (idx + 1) & mask_;
                }
            }

            [[nodiscard]] bool contains(OrderID id) const noexcept {
                return find(id) != nullptr;
            }

            bool insert(OrderID id, Order* order){
                if((size_ + tombstones_ + 1)*10 >= slots_.size()*7){
                    rehash(slots_.size()*2);
                }
                const std::uint64_t key = id.get();
                std::size_t idx = hash64(key) & mask_;
                std::size_t first_tombstone = slots_.size();
                while(true){
                    Slot& s = slots_[idx];
                    if(s.state == SlotState::Empty){
                        const std::size_t target = (first_tombstone != slots_.size()) ? first_tombstone : idx;
                        if(slots_[target].state == SlotState::Tombstone){
                            --tombstones_;
                        }
                        slots_[target] = Slot{key, order, SlotState::Occupied};
                        ++size_;
                        return true;
                    }
                    if(s.state == SlotState::Tombstone){
                        if(first_tombstone == slots_.size()){
                            first_tombstone = idx;
                        }
                    }
                    else if(s.raw_id == key){
                        s.order = order;
                        return false;
                    }
                    idx = (idx + 1) & mask_;
                }
                
            }

            bool erase(OrderID id) {
                const std::uint64_t key = id.get();
                std::size_t idx = hash64(key) & mask_;
                while (true) {
                    Slot& s = slots_[idx];
                    if(s.state == SlotState::Empty) {
                        return false;
                    }
                    if(s.state == SlotState::Occupied && s.raw_id == key) {
                        s.order = nullptr;
                        s.state = SlotState::Tombstone;
                        --size_;
                        ++tombstones_;
                        return true;
                    }
                    idx = (idx + 1) & mask_;
                }
            }

            [[nodiscard]] std::size_t size() const noexcept {
                return size_;
            }
            [[nodiscard]] bool empty() const noexcept {
                return size_ == 0;
            }
        
        private :
            static std::size_t nextPowerOf2(std::size_t n) noexcept {
                std::size_t cap = 16;
                while(cap < n) cap <<= 1;
                return cap;
            }

            static std::uint64_t hash64(std::uint64_t x) noexcept {
                x += 0x9e3779b97f4a7c15ULL;
                x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
                x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
                return x ^ (x >> 31);
            }

            void rehash(std::size_t new_cap){
                new_cap = nextPowerOf2(new_cap);
                std::vector<Slot> old = std::move(slots_);
                slots_.assign(new_cap, Slot{});
                mask_ = new_cap - 1;
                size_ = 0;
                tombstones_ = 0;

                for(const Slot& s : old){
                    if(s.state == SlotState::Occupied) insert(OrderID{s.raw_id}, s.order);
                }
            }

            std::vector<Slot> slots_;
            std::size_t mask_ = 0;
            std::size_t size_ = 0;
            std::size_t tombstones_ = 0;
    };
}