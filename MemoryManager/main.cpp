//
// Created by gonch2 on 09.12.2026.
//

#include "FixedSizeAllocator.h"

int main() {

    FSAHeap fsa = FSAHeap();
    fsa.Init();
    void* p = fsa.Allocate(60);

    return 0;
}
