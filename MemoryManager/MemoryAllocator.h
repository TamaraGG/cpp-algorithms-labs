//
// Created by gonch2 on 02.12.2026.
//

#ifndef LABS_MEMORYALLOCATOR_H
#define LABS_MEMORYALLOCATOR_H
#include "FixedSizeAllocator.h"
#include "CoalesceAllocator.h"

using fixed_size_allocator::FSAHeap, coalesce_allocator::CoalesceAllocator;

class MemoryAllocator {
    struct DirectBlock {
        DirectBlock* next_;

#ifndef NDEBUG
        size_t size_;
#endif

        void* GetData();
    };

    static constexpr size_t kDirectDataOffset =
        (sizeof(DirectBlock) + CoalesceAllocator::kBlockAlignment - 1) &
        ~(CoalesceAllocator::kBlockAlignment - 1);

    FSAHeap fsa_;
    CoalesceAllocator ca_;
    DirectBlock* direct_blocks_ = nullptr;
    bool initialized_ = false;

public:
    MemoryAllocator();
    virtual ~MemoryAllocator();

    virtual void Init();
    virtual void Destroy();

    virtual void *Alloc(size_t size);
    virtual void Free(void *p);

#ifndef NDEBUG
    virtual void DumpStat() const;
    virtual void DumpBlocks() const;
#endif

private:
    bool TryFreeDirect(void* ptr);
};


#endif //LABS_MEMORYALLOCATOR_H
