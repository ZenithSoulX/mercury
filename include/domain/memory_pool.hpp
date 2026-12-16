#pragma once
#include "core/types.hpp"
#include <cstddef>
#include <new>
#include <memory>
#include <utility>

namespace mercury{
    static constexpr std::size_t defaultCapacity = 65536;
    template<typename T>
    class MemoryPool{
        public :
            explicit MemoryPool(std::size_t capacity = defaultCapacity) : capacity_(capacity), slab_{}, head_{nullptr}{
                to_construct();
            }
            MemoryPool(const MemoryPool&) = delete;
            MemoryPool& operator=(const MemoryPool&) = delete;
            MemoryPool(MemoryPool&&) = delete;
            MemoryPool& operator=(MemoryPool&&) = delete;

            template<typename... Args>
            T* allocate(Args&&... args){
                if(head_ == nullptr) return nullptr;
                Slot* slot = head_;
                head_ = head_->next_free;
                return std::construct_at(reinterpret_cast<T*>(slot->storage), std::forward<Args>(args)...);
            }

            void destroy(T* obj){
                if(obj == nullptr) return;
                std::destroy_at(obj);
                Slot* slot = std::launder(reinterpret_cast<Slot*>(obj));
                slot->next_free = head_;
                head_ = slot;
            }

        private :
            union Slot{
                alignas(T) unsigned char storage[sizeof(T)];
                Slot* next_free;
            };

            std::size_t capacity_;
            std::unique_ptr<Slot[]> slab_;
            Slot* head_ = nullptr;

            void to_construct(){
                slab_ = std::make_unique<Slot[]>(capacity_);
                if(capacity_ > 0){
                    for(std::size_t i = 0; i < capacity_ - 1; ++i){
                        slab_[i].next_free = &slab_[i+1];
                    }
                    slab_[capacity_ - 1].next_free = nullptr;
                }
                head_ = (capacity_ > 0) ? &slab_[0] : nullptr;
            }
    };
}