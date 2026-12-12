//
// Created by gonch2 on 11.12.2026.
//

#ifndef LABS_COALESCEALLOCATOR_H
#define LABS_COALESCEALLOCATOR_H
#include <bit>
#include <cstddef>
#include <cstdint>

using std::size_t, std::bit_width;

namespace coalesce_allocator {

    class CoalesceAllocator {
    public:
        static constexpr size_t kMaxRequestSize = 10 * 1024 * 1024;
        static constexpr size_t kBlockAlignment = 8;

    private:
        struct RegionHeader {
            RegionHeader* next_;
        };

        struct BlockHeader {
        private:
            static constexpr std::uint32_t kAllocated = 0b001;
            static constexpr std::uint32_t kFlagsMask = 0b111;

            uint32_t size_and_flags_ = 0;
            uint32_t prev_size_ = 0;
        public:
            void Set(uint32_t size, bool allocated);
            void SetSize(uint32_t size);
            uint32_t GetSize() const;
            bool IsAllocated() const;
            void SetIsAllocated(bool allocated);
            void SetPrevSize(uint32_t prev_size);
            uint32_t GetPrevSize() const;
        };

        struct FreeBlock {
            BlockHeader header_;
            FreeBlock* prev_ = nullptr;
            FreeBlock* next_ = nullptr;
        };

        struct AllocatedBlock {
            BlockHeader header_;
        };

        static constexpr size_t kRegionSize = 16 * 1024 * 1024;
        static constexpr size_t kRegionBlockSize = kRegionSize + sizeof(BlockHeader);
        static constexpr size_t kMinBlockSize = sizeof(FreeBlock);  // 24
        static constexpr size_t kMaxClassBlockSize = kMaxRequestSize + sizeof(BlockHeader);

        static constexpr size_t kNumberOfClasses = 256;
        static constexpr size_t kNumberOfLists = kNumberOfClasses + 1;

        static constexpr size_t kClassWidth = (kMaxClassBlockSize - kMinBlockSize) / kNumberOfClasses + 1;

        static constexpr int kFirstClass = bit_width(kMinBlockSize);

        size_t data_offset_;

        RegionHeader* regions_list_;
        FreeBlock* free_lists_[kNumberOfLists];

        size_t live_blocks_ = 0;

    public:
        CoalesceAllocator();
        ~CoalesceAllocator();

        CoalesceAllocator(const CoalesceAllocator&) = delete;
        CoalesceAllocator& operator=(const CoalesceAllocator&) = delete;
        CoalesceAllocator(CoalesceAllocator&&) = delete;
        CoalesceAllocator& operator=(CoalesceAllocator&&) = delete;

        void Init();
        void Destroy();

        void* Allocate(size_t size);
        void Free(void* ptr);
        bool TryFree(void* ptr);

#ifndef NDEBUG
        void DumpStat() const;
        void DumpBlocks() const;
#endif

    private:
        void* ReserveRegion();
        BlockHeader* FindBlockInRegion(RegionHeader* region, const void* ptr) const;
        static bool IsValidBlockSize(size_t block_size, size_t remaining);
        static size_t GetClassIndex(size_t block_size);
        FreeBlock* SplitBlock(FreeBlock* free_block, size_t required_size);
        BlockHeader* GetNextBlockHeader(BlockHeader* block) const;
        void UpdateNextBlockPrevSize(BlockHeader* block) const;
        void RemoveFromFreeList(FreeBlock* block, size_t size_class_idx);
        void AddToFreeList(FreeBlock* block, size_t size_class_idx);
        FreeBlock* FindFreeBlock(size_t size) const;
        static size_t FullBlockSize(size_t size);
        FreeBlock* Coalesce(FreeBlock* block);

    };


}

#endif //LABS_COALESCEALLOCATOR_H
