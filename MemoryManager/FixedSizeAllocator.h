//
// Created by gonch2 on 04.12.2026.
//
#ifndef LABS_FIXEDSIZEALLOCATOR_H
#define LABS_FIXEDSIZEALLOCATOR_H

#include <cstddef>
#include <cstdint>

using std::size_t;

namespace fixed_size_allocator
{
    struct Page {
        struct PageMetadata {
            void* page_;
            PageMetadata* prev_;
            PageMetadata* next_;
            uint16_t num_free_blocks_; // 16 * 1024 / 16 = 1024 blocks => 2 bytes is enough
            uint16_t num_initialized_blocks_;
            uint16_t next_free_block_idx_;
            size_t block_size_;
        };
        void* metadata_;
        void* page_;
    };

    class PageHeap {
        static constexpr size_t kRegionSize = 32 * 1024 * 1024;
        static constexpr size_t kPageSize = 16 * 1024;
        static constexpr size_t kPagesMetadataSize = sizeof(Page::PageMetadata) * kRegionSize / kPageSize;

        struct RegionHeader {
            RegionHeader* next_;
            uint16_t last_commited_page_idx_;
            uint16_t num_free_pages_;
            std::byte page_statuses_[kRegionSize / kPageSize];
        };

        size_t data_offset_;
        RegionHeader* regions_list_;

    public:
        PageHeap();
        ~PageHeap();
        void Init();
        void Destroy();

        Page GivePage();
        bool ReturnPage(void* page);
        static uint16_t GetPageSize() ;
        Page::PageMetadata* GetPageMetadata(void* page) const;

#ifndef NDEBUG
        void DumpStat() const;
        void DumpBlocks() const;
#endif

    private:
#ifndef NDEBUG
        static void DumpPageBlocks(const Page::PageMetadata& page);
#endif

        RegionHeader* ReserveRegion();
        static uint16_t FindFreePageIdx(const RegionHeader* region);
        static uint16_t GetPagesCount();

        std::byte* GetPageAddress(RegionHeader* region, uint16_t page_idx) const;
        static Page::PageMetadata* GetPageMetadataAddress(RegionHeader* region, uint16_t page_idx);
    };

    class FSA {
        size_t block_size_;
        uint16_t num_blocks_per_page_;
        size_t num_allocated_blocks_;
        Page::PageMetadata* first_free_page_;

        PageHeap* page_heap_;

    public:
        FSA(size_t blockSize, PageHeap* pageHeap);
        ~FSA();
        void Init();
        void Destroy();
        void* Allocate();
        void Free(void* ptr, Page::PageMetadata* page_meta);
        bool TryFree(void* ptr, Page::PageMetadata* page_meta);

#ifndef NDEBUG
        void DumpStat() const;
#endif

    private:
        Page::PageMetadata* AddPage();
        // void RemovePage(void* page);
        void RemovePageFromFreeList(Page::PageMetadata* page);
        void AddPageToFreeList(Page::PageMetadata* page_meta);

        bool CheckBlockBeforeFree(void* ptr, const Page::PageMetadata* page_meta) const;

        // PageMetadata* GetPage(void* ptr) const;
        // PageMetadata* GetFirstPage() const;
    };


    class FSAHeap {
        static constexpr int kNumFSA = 6;
        static constexpr size_t kFSASizes[kNumFSA] = {16, 32, 64, 128, 256, 512};
        PageHeap page_heap_;
        FSA fsa_list_[kNumFSA];

    public:
        static constexpr size_t kMaxRequestSize = kFSASizes[kNumFSA - 1];

        FSAHeap();

        void Init();
        void Destroy();

        void* Allocate(size_t size);
        void Free(void* ptr);
        bool TryFree(void* ptr);

#ifndef NDEBUG
        void DumpStat() const;
        void DumpBlocks() const;
#endif

    };
}

#endif //LABS_FIXEDSIZEALLOCATOR_H
