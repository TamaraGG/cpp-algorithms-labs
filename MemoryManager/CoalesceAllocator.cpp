//
// Created by gonch2 on 11.12.2026.
//
#include "CoalesceAllocator.h"

#include <windows.h>
#include <cassert>
#include <new>

#ifndef NDEBUG
#include <iostream>
#endif

using std::uint32_t;

namespace coalesce_allocator {

    void CoalesceAllocator::BlockHeader::Set(uint32_t size, bool allocated) {
        assert((size & kFlagsMask) == 0);
        size_and_flags_ = size | (allocated ? kAllocated : 0u);
    }

    void CoalesceAllocator::BlockHeader::SetSize(uint32_t size) {
        assert((size & kFlagsMask) == 0);
        size_and_flags_ = (size & ~kFlagsMask) | (size_and_flags_ & kFlagsMask);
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
        void* region = ReserveRegion();
        assert(region != nullptr);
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

        ++live_blocks_;
        return reinterpret_cast<std::byte*>(free_block) + sizeof(BlockHeader);
    }

    void CoalesceAllocator::Free(void* ptr) {
        if (!TryFree(ptr)) {
            assert(false && "Pointer does not refer to an allocated coalesce block.");
        }
    }

    bool CoalesceAllocator::TryFree(void* ptr) {
        const auto address = reinterpret_cast<std::uintptr_t>(ptr);
        for (auto* region = regions_list_; region != nullptr; region = region->next_) {
            const auto begin = reinterpret_cast<std::uintptr_t>(region) + data_offset_;
            if (address < begin + sizeof(BlockHeader) || address - begin >= kRegionBlockSize) {
                continue;
            }

            BlockHeader* block = FindBlockInRegion(region, ptr);
            if (block == nullptr || !block->IsAllocated()) {
                return false;
            }

            uint32_t block_size = block->GetSize();
            uint32_t prev_block_size = block->GetPrevSize();

            auto* free_block = new(block) FreeBlock{};
            free_block->header_.Set(block_size, false);
            free_block->header_.SetPrevSize(prev_block_size);

            FreeBlock* coalesced_block = Coalesce(free_block);
            AddToFreeList(coalesced_block, GetClassIndex(coalesced_block->header_.GetSize()));

            --live_blocks_;
            return true;
        }

        return false;
    }

#ifndef NDEBUG
    void CoalesceAllocator::DumpStat() const {
        size_t num_free_blocks = 0;
        for (const auto* head : free_lists_) {
            for (const auto* block = head; block != nullptr; block = block->next_) {
                ++num_free_blocks;
            }
        }

        std::cout << "\n===================\n";
        std::cout << "-- Coalesce blocks --\n"
                  << "allocated " << live_blocks_ << ", free " << num_free_blocks << '\n';

        std::cout << "-- Coalesce OS regions --\n";
        for (const auto* region = regions_list_; region != nullptr; region = region->next_) {
            std::cout << region << ", requested " << data_offset_ + kRegionBlockSize << " bytes\n";
        }
        std::cout << "===================\n";
    }

    void CoalesceAllocator::DumpBlocks() const {
        std::cout << "-- Coalesce allocated blocks --\n";
        for (const auto* region = regions_list_; region != nullptr; region = region->next_) {
            auto* block = reinterpret_cast<const std::byte*>(region) + data_offset_;
            size_t remaining = kRegionBlockSize;

            while (remaining >= sizeof(BlockHeader)) {
                const auto* header = reinterpret_cast<const BlockHeader*>(block);
                const size_t block_size = header->GetSize();
                if (!IsValidBlockSize(block_size, remaining)) {
                    assert(false && "Invalid block size in coalesce region");
                    break;
                }

                if (header->IsAllocated()) {
                    std::cout << block + sizeof(BlockHeader) << ", " << block_size - sizeof(BlockHeader) << " bytes\n";
                }

                block += block_size;
                remaining -= block_size;
            }
        }
    }
#endif

    CoalesceAllocator::BlockHeader* CoalesceAllocator::FindBlockInRegion(
        RegionHeader* region, const void* ptr
    ) const {
        auto* cursor = reinterpret_cast<std::byte*>(region) + data_offset_;
        size_t remaining = kRegionBlockSize;

        while (remaining >= sizeof(BlockHeader)) {
            auto* header = reinterpret_cast<BlockHeader*>(cursor);
            const size_t block_size = header->GetSize();
            if (!IsValidBlockSize(block_size, remaining)) {
                return nullptr;
            }

            if (cursor + sizeof(BlockHeader) == ptr) {
                return header;
            }

            cursor += block_size;
            remaining -= block_size;
        }

        return nullptr;
    }

    bool CoalesceAllocator::IsValidBlockSize(size_t block_size, size_t remaining) {
        return block_size >= kMinBlockSize && block_size <= remaining && block_size % kBlockAlignment == 0;
    }

    void* CoalesceAllocator::ReserveRegion() {
        char* p = static_cast<char*>(VirtualAlloc(
            nullptr, data_offset_ + kRegionBlockSize,
            MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE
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

    CoalesceAllocator::BlockHeader* CoalesceAllocator::GetNextBlockHeader(BlockHeader* block) const {
        const auto address = reinterpret_cast<std::uintptr_t>(block);
        for (auto* region = regions_list_; region != nullptr; region = region->next_) {
            const auto begin = reinterpret_cast<std::uintptr_t>(region) + data_offset_;
            if (address < begin || address - begin >= kRegionBlockSize) {
                continue;
            }

            const size_t bytes_to_end = kRegionBlockSize - (address - begin);
            const size_t block_size = block->GetSize();
            if (block_size == 0 || block_size > bytes_to_end ||
                bytes_to_end - block_size < sizeof(BlockHeader)) {
                return nullptr;
            }

            auto* next_address = reinterpret_cast<std::byte*>(block) + block_size;
            return reinterpret_cast<BlockHeader*>(next_address);
        }

        return nullptr;
    }

    void CoalesceAllocator::UpdateNextBlockPrevSize(BlockHeader* block) const {
        if (auto* next = GetNextBlockHeader(block); next != nullptr) {
            next->SetPrevSize(block->GetSize());
        }
    }

    void CoalesceAllocator::RemoveFromFreeList(FreeBlock* block, size_t size_class_idx) {
        if (block->prev_ != nullptr) {
            block->prev_->next_ = block->next_;
        } else {
            free_lists_[size_class_idx] = block->next_;
        }
        if (block->next_ != nullptr) {
            block->next_->prev_ = block->prev_;
        }

        block->prev_ = nullptr;
        block->next_ = nullptr;
    }

    // TODO: add biasing
    void CoalesceAllocator::AddToFreeList(FreeBlock* block, size_t size_class_idx) {
        auto*& head = free_lists_[size_class_idx];
        block->prev_ = nullptr;
        block->next_ = head;
        if (head != nullptr) {
            head->prev_ = block;
        }
        head = block;
    }

    CoalesceAllocator::FreeBlock* CoalesceAllocator::FindFreeBlock(size_t size) const {
        size_t size_class_idx = GetClassIndex(size);

        while (size_class_idx <= kNumberOfClasses) {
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
        const size_t aligned_size =
            (size + sizeof(BlockHeader) + kBlockAlignment - 1) & ~(kBlockAlignment - 1);
        return aligned_size < kMinBlockSize ? kMinBlockSize : aligned_size;
    }

    CoalesceAllocator::FreeBlock* CoalesceAllocator::Coalesce(FreeBlock* block) {
        BlockHeader* header = &block->header_;
        auto* next_header = GetNextBlockHeader(header);
        if (header->GetPrevSize() != 0) {
            auto* prev_header = reinterpret_cast<BlockHeader*>(
                reinterpret_cast<std::byte*>(block) - header->GetPrevSize()
                );
            if (!prev_header->IsAllocated()) {
                size_t new_size = header->GetSize() + prev_header->GetSize();
                RemoveFromFreeList(reinterpret_cast<FreeBlock*>(prev_header), GetClassIndex(prev_header->GetSize()));
                prev_header->SetSize(new_size);
                header = prev_header;
            }

        }

        if (next_header != nullptr && !next_header->IsAllocated()) {
            size_t new_size = header->GetSize() + next_header->GetSize();
            RemoveFromFreeList(reinterpret_cast<FreeBlock*>(next_header), GetClassIndex(next_header->GetSize()));
            header->SetSize(new_size);
        }

        UpdateNextBlockPrevSize(header);
        return reinterpret_cast<FreeBlock*>(header);
    }
}






