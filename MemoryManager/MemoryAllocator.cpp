//
// Created by gonch2 on 02.12.2026.
//

#include "MemoryAllocator.h"

#include <cassert>
#include <new>
#include <windows.h>

#ifndef NDEBUG
#include <iostream>
#endif

void* MemoryAllocator::DirectBlock::GetData() {
    return reinterpret_cast<std::byte*>(this) + kDirectDataOffset;
}

MemoryAllocator::MemoryAllocator() : fsa_(FSAHeap()), ca_(CoalesceAllocator()) {
}

MemoryAllocator::~MemoryAllocator() {
    assert(!initialized_ && "Call Destroy() before destroying MemoryAllocator");

    if (initialized_) {
        MemoryAllocator::Destroy();
    }
}

void MemoryAllocator::Init() {
    assert(!initialized_);
    fsa_.Init();
    ca_.Init();
    initialized_ = true;
}

void MemoryAllocator::Destroy() {
    assert(initialized_);
    assert(direct_blocks_ == nullptr && "Memory allocator still has direct blocks");

    while (direct_blocks_ != nullptr) {
        if (!TryFreeDirect(direct_blocks_->GetData())) {
            assert(false && "Failed to release a direct block");
            return;
        }
    }

    fsa_.Destroy();
    ca_.Destroy();
    initialized_ = false;
}

void* MemoryAllocator::Alloc(size_t size) {
    assert(initialized_);

    if (size <= FSAHeap::kMaxRequestSize) {
        return fsa_.Allocate(size);
    }
    if (size <= CoalesceAllocator::kMaxRequestSize) {
        return ca_.Allocate(size);
    }
    if (size > SIZE_MAX - kDirectDataOffset) {
        return nullptr;
    }

    void* ptr = VirtualAlloc(nullptr, size + kDirectDataOffset,
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (ptr == nullptr) {
        return nullptr;
    }

    direct_blocks_ = new(ptr) DirectBlock{.next_ = direct_blocks_};
#ifndef NDEBUG
    direct_blocks_->size_ = size;
#endif
    return direct_blocks_->GetData();
}

void MemoryAllocator::Free(void* ptr) {
    assert(initialized_);
    if (!fsa_.TryFree(ptr) && !ca_.TryFree(ptr) && !TryFreeDirect(ptr)) {
        assert(false && "Pointer does not refer to an allocated block");
    }
}

#ifndef NDEBUG

void MemoryAllocator::DumpStat() const {
    assert(initialized_);

    std::cout << "\n==== DUMP STAT ====\n";

    fsa_.DumpStat();
    ca_.DumpStat();

    std::cout << "\n===================\n";
    std::cout << "-- Direct OS regions --\n";
    size_t num_direct_blocks = 0;
    for (const auto* block = direct_blocks_; block != nullptr; block = block->next_) {
        std::cout << block << ", requested " << block->size_ + kDirectDataOffset << " bytes\n";
        ++num_direct_blocks;
    }
    std::cout << "allocated " << num_direct_blocks << ", free 0\n";
    std::cout << "===================\n";
}

void MemoryAllocator::DumpBlocks() const {
    assert(initialized_);

    std::cout << "\n\n==== DUMP BLOCKS ====\n";

    fsa_.DumpBlocks();
    ca_.DumpBlocks();

    std::cout << "-- Direct OS blocks --\n";
    for (auto* block = direct_blocks_; block != nullptr; block = block->next_) {
        std::cout << block->GetData() << ", " << block->size_ << " bytes\n";
    }
}
#endif

bool MemoryAllocator::TryFreeDirect(void* ptr) {
    DirectBlock** block = &direct_blocks_;
    while (*block != nullptr) {
        if ((*block)->GetData() == ptr) {
            DirectBlock* next = (*block)->next_;
            if (!VirtualFree(*block, 0, MEM_RELEASE)) {
                return false;
            }
            *block = next;
            return true;
        }
        block = &(*block)->next_;
    }
    return false;
}
