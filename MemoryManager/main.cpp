//
// Created by gonch2 on 09.12.2026.
//

#include "MemoryAllocator.h"

int main() {

    MemoryAllocator allocator;
    allocator.Init();

    void* blocks[] = {
        allocator.Alloc(14), // FSA 16
        allocator.Alloc(200), // FSA 256
        allocator.Alloc(201), // FSA 256
        allocator.Alloc(1024), // Coalesce
        allocator.Alloc(11 * 1024 * 1024) // Direct OS
    };

#ifndef NDEBUG
    allocator.DumpStat();
    allocator.DumpBlocks();
#endif

    bool all_allocated = true;
    for (void* block : blocks) {
        if (block != nullptr) {
            allocator.Free(block);
        } else {
            all_allocated = false;
        }
    }
    allocator.Destroy();

    return all_allocated ? 0 : 1;
}
