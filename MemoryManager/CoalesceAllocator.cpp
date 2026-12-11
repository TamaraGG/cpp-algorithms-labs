//
// Created by gonch2 on 11.12.2026.
//
#include "CoalesceAllocator.h"

#include <windows.h>
#include <cassert>
#include <new>

using std::uint32_t;

namespace CoalesceAllocator {
    void CoalesceAllocator::BlockHeader::Set(uint32_t size, bool allocated) {
        assert((size & kFlagsMask) == 0);
        size_and_flags_ = size | (allocated ? kAllocated : 0u);
    }

    void CoalesceAllocator::BlockHeader::SetPrevSize(std::uint32_t size) {
        assert((size & kFlagsMask) == 0);
        prev_size_ = size;
    }

    std::uint32_t CoalesceAllocator::BlockHeader::GetPrevSize() const {
        return prev_size_;
    }

    uint32_t CoalesceAllocator::BlockHeader::GetSize() const {
        return size_and_flags_ & ~kFlagsMask;
    }

    bool CoalesceAllocator::BlockHeader::IsAllocated() const {
        return (size_and_flags_ & kAllocated) != 0;
    }

    void CoalesceAllocator::BlockHeader::SetIsAllocated(bool allocated) {
        size_and_flags_ = (size_and_flags_ & ~kAllocated) | (allocated ? kAllocated : 0u);
    }

    CoalesceAllocator::CoalesceAllocator() : regions_list_(nullptr), free_lists_{nullptr}  {
        SYSTEM_INFO sys_info;
        GetSystemInfo(&sys_info);
        DWORD os_page_size_ = sys_info.dwPageSize;

        data_offset_ = ((sizeof(RegionHeader) + os_page_size_ - 1) / os_page_size_) * os_page_size_;
    }

    CoalesceAllocator::~CoalesceAllocator() {
        Destroy();
    }

    void CoalesceAllocator::Init() {
        ReserveRegion();
    }

    void CoalesceAllocator::Destroy() {
        assert(live_blocks_ == 0 && "Coalesce allocator still has allocated blocks");

        for (auto& head : free_lists_) {
            head = nullptr;
        }

        while (regions_list_ != nullptr) {
            auto* region = regions_list_;
            auto* next = region->next_;

            if (!VirtualFree(region, 0, MEM_RELEASE)) {
                assert(false && "Failed to release region in coalesce allocator.");
                return;
            }

            regions_list_ = next;
        }

        live_blocks_ = 0;
    }

    void* CoalesceAllocator::Allocate(const size_t size) {
        if (size > kMaxRequestSize) {
            return nullptr;
        }

        const size_t required_size = FullBlockSize(size);
        FreeBlock* free_block = FindFreeBlock(required_size);
        if (free_block == nullptr) {
            void* region = ReserveRegion();
            if (region == nullptr) {
                return nullptr;
            }
            free_block = reinterpret_cast<FreeBlock*>(static_cast<std::byte*>(region) + data_offset_);
        }

        RemoveFromFreeList(free_block, GetClassIndex(free_block->header_.GetSize()));

        FreeBlock* new_block = SplitBlock(free_block, required_size);
        if (new_block != nullptr) {
            AddToFreeList(new_block, GetClassIndex(new_block->header_.GetSize()));
        }
        free_block->header_.SetIsAllocated(true);

        return reinterpret_cast<std::byte*>(free_block) + sizeof(BlockHeader);
    }

    void* CoalesceAllocator::ReserveRegion() {
        char* p = static_cast<char*>(VirtualAlloc(
            nullptr, data_offset_ + kRegionBlockSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE
            ));

        if (p == nullptr) {
            return nullptr;
        }

        new(p) RegionHeader{
            .next_ = nullptr
        };
        auto* region_header = reinterpret_cast<RegionHeader*>(p);

        RegionHeader** region = &regions_list_;
        while (*region != nullptr) {
            region = &(*region)->next_;
        }
        *region = region_header;

        auto* free_block = reinterpret_cast<FreeBlock*>(p + data_offset_);

        new(free_block) FreeBlock{
            .header_ = BlockHeader{},
            .prev_ = nullptr,
            .next_ = nullptr
        };

        free_block->header_.Set(static_cast<uint32_t>(kRegionBlockSize), false);
        free_block->header_.SetPrevSize(0);

        AddToFreeList(free_block, GetClassIndex(kRegionBlockSize));

        return region_header;
    }

    size_t CoalesceAllocator::GetClassIndex(size_t block_size) {
        assert(block_size >= kMinBlockSize);

        if (block_size > kMaxClassBlockSize) {
            return kNumberOfClasses;
        }
        return (block_size - kMinBlockSize) / kClassWidth;
    }

    CoalesceAllocator::FreeBlock* CoalesceAllocator::SplitBlock(FreeBlock* free_block, const size_t required_size) {
        const size_t remainder_size = free_block->header_.GetSize() - required_size;
        if (remainder_size < kMinBlockSize) {
            return nullptr;
        }

        auto* remainder_address = reinterpret_cast<std::byte*>(free_block) + required_size;
        auto* remainder = new(remainder_address) FreeBlock{};
        remainder->header_.Set(static_cast<uint32_t>(remainder_size), false);
        remainder->header_.SetPrevSize(static_cast<uint32_t>(required_size));
        free_block->header_.Set(static_cast<uint32_t>(required_size), false);
        UpdateNextBlockPrevSize(&remainder->header_);
        return remainder;
    }

    void CoalesceAllocator::UpdateNextBlockPrevSize(BlockHeader* block) const {
        const auto address = reinterpret_cast<std::uintptr_t>(block);
        for (auto* region = regions_list_; region != nullptr; region = region->next_) {
            const auto begin = reinterpret_cast<std::uintptr_t>(region) + data_offset_;
            if (address < begin || address - begin >= kRegionBlockSize) {
                continue;
            }

            const size_t bytes_to_end = kRegionBlockSize - (address - begin);
            const uint32_t block_size = block->GetSize();
            assert(block_size <= bytes_to_end);
            if (block_size < bytes_to_end) {
                auto* next_address = reinterpret_cast<std::byte*>(block) + block_size;
                auto* next = reinterpret_cast<BlockHeader*>(next_address);
                next->SetPrevSize(block_size);
            }
            return;
        }

        assert(false && "Block does not belong to a coalesce region.");
    }

    void CoalesceAllocator::RemoveFromFreeList(FreeBlock* block, size_t size_class_idx) {
        if (block->next_ == nullptr && block->prev_ == nullptr) {
            free_lists_[size_class_idx] = nullptr;
        } else {
            if (block->next_ != nullptr) {
                block->next_->prev_ = block->prev_;
            }
            if (block->prev_ != nullptr) {
                block->prev_->next_ = block->next_;
            }
        }

        block->prev_ = nullptr;
        block->next_ = nullptr;
    }

    void CoalesceAllocator::AddToFreeList(FreeBlock* block, size_t size_class_idx) {
        if (free_lists_[size_class_idx] != nullptr) {
            free_lists_[size_class_idx]->prev_ = block;
        }
        free_lists_[size_class_idx] = block;
    }

    CoalesceAllocator::FreeBlock* CoalesceAllocator::FindFreeBlock(size_t size) const {
        size_t size_class_idx = GetClassIndex(size);

        while (size_class_idx != kNumberOfClasses) {
            FreeBlock* free_block = free_lists_[size_class_idx];
            while (free_block != nullptr) {

                if (free_block->header_.GetSize() >= size) {
                    return free_block;
                }

                free_block = free_block->next_;
            }
            size_class_idx += 1;
        }
        return nullptr;
    }

    size_t CoalesceAllocator::FullBlockSize(const size_t size) {
        constexpr size_t kAlignment = 8;
        const size_t aligned_size = (size + sizeof(BlockHeader) + kAlignment - 1) & ~(kAlignment - 1);
        return aligned_size < kMinBlockSize ? kMinBlockSize : aligned_size;
    }
}






