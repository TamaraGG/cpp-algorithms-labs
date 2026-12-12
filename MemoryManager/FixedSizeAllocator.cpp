//
// Created by gonch2 on 04.12.2026.
//

#include "FixedSizeAllocator.h"

#include <cassert>
#include <iterator>
#include <windows.h>
#include <new>
#include <ranges>

#ifndef NDEBUG
#include <iostream>
#endif

namespace fixed_size_allocator {
    // PAGE HEAP

    static bool IsBlockFree(const Page::PageMetadata& page, size_t index) {
        const auto* address = static_cast<const std::byte*>(page.page_);
        uint16_t free_idx = page.next_free_block_idx_;
        while (free_idx < page.num_initialized_blocks_) {
            if (free_idx == index) {
                return true;
            }
            free_idx = *reinterpret_cast<const uint16_t*>(address + free_idx * page.block_size_);
        }
        return false;
    }



    PageHeap::PageHeap() : regions_list_(nullptr) {
        SYSTEM_INFO sys_info;
        GetSystemInfo(&sys_info);
        DWORD os_page_size_ = sys_info.dwPageSize;

        data_offset_ = ((sizeof(RegionHeader) + kPagesMetadataSize + os_page_size_ - 1) / os_page_size_) * os_page_size_;
    }

    PageHeap::~PageHeap() {
        Destroy();
    }

    void PageHeap::Init() {
        ReserveRegion();
    }

    void PageHeap::Destroy() {
        while (regions_list_ != nullptr) {
            RegionHeader* region = regions_list_;
            RegionHeader* nextRegion = region->next_;
            if (!VirtualFree(region, 0, MEM_RELEASE)) {
                return;
            }
            regions_list_ = nextRegion;
        }
    }

    Page PageHeap::GivePage() {
        RegionHeader* region;
        uint16_t free_page_idx = 0;

        for (region = regions_list_; region != nullptr; region = region->next_) {
            if (region->num_free_pages_ != 0) {
                free_page_idx = FindFreePageIdx(region);
                if (free_page_idx != GetPagesCount()) {
                    break;
                }
            }
        }
        if (region == nullptr) {
            region = ReserveRegion();
            if (region == nullptr) {
                return Page{};
            }
            free_page_idx = 0;
        }

        void* page_ptr = GetPageAddress(region, free_page_idx);
        Page::PageMetadata* page_meta_ptr = GetPageMetadataAddress(region, free_page_idx);

        if (!VirtualAlloc(page_ptr, kPageSize, MEM_COMMIT, PAGE_READWRITE)) {
            return Page{};
        }

        region->page_statuses_[free_page_idx] = std::byte{1};
        region->last_commited_page_idx_ = free_page_idx;
        --region->num_free_pages_;

        return Page{.metadata_ = page_meta_ptr, .page_ = page_ptr};
    }

    bool PageHeap::ReturnPage(void* page) {
        RegionHeader* region = regions_list_;
        while (region != nullptr) {
            const auto begin = reinterpret_cast<std::uintptr_t>(GetPageAddress(region, 0));
            const auto address = reinterpret_cast<std::uintptr_t>(page);

            if (address >= begin && address - begin < kRegionSize) {
                const auto offset = address - begin;
                const auto page_idx = static_cast<uint16_t>(offset / kPageSize);

                assert(offset  % kPageSize == 0);
                assert(region->page_statuses_[page_idx] == std::byte{1});

                if (!VirtualFree(GetPageAddress(region, page_idx), kPageSize, MEM_DECOMMIT)) {
                    return false;
                }

                region->page_statuses_[page_idx] = std::byte{0};
                ++region->num_free_pages_;

                return true;
            }
            region = region->next_;
        }
        return false;
    }

    uint16_t PageHeap::GetPageSize() {
        return kPageSize;
    }

    Page::PageMetadata* PageHeap::GetPageMetadata(void* page) const {
        RegionHeader* region = regions_list_;
        while (region != nullptr) {
            const auto begin = reinterpret_cast<std::uintptr_t>(GetPageAddress(region, 0));
            const auto address = reinterpret_cast<std::uintptr_t>(page);

            if (address >= begin && address - begin < kRegionSize) {
                const auto page_idx = static_cast<uint16_t>((address - begin) / kPageSize);

                if (region->page_statuses_[page_idx] != std::byte{1}) {
                    return nullptr;
                }

                return GetPageMetadataAddress(region, page_idx);
            }
            region = region->next_;
        }
        return nullptr;
    }

#ifndef NDEBUG
    void PageHeap::DumpStat() const {
        std::cout << "-- FSA OS regions== \n";
        for (const auto* region = regions_list_; region != nullptr; region = region->next_) {
            const size_t committed_size = data_offset_ + (GetPagesCount() - region->num_free_pages_) * kPageSize;
            std::cout << region << ", reserved " << data_offset_ + kRegionSize
                      << " bytes, committed " << committed_size << " bytes\n";
        }
    }

    void PageHeap::DumpBlocks() const {
        std::cout << "-- FSA allocated blocks --\n";
        for (auto* region = regions_list_; region != nullptr; region = region->next_) {
            for (uint16_t page_idx = 0; page_idx < GetPagesCount(); ++page_idx) {
                if (region->page_statuses_[page_idx] == std::byte{1}) {
                    DumpPageBlocks(*GetPageMetadataAddress(region, page_idx));
                }
            }
        }
    }

    void PageHeap::DumpPageBlocks(const Page::PageMetadata& page) {
        const auto* address = static_cast<const std::byte*>(page.page_);
        for (uint16_t index = 0; index < page.num_initialized_blocks_; ++index) {
            if (!IsBlockFree(page, index)) {
                std::cout << address + index * page.block_size_ << ", " << page.block_size_ << " bytes\n";
            }
        }
    }
#endif

    PageHeap::RegionHeader* PageHeap::ReserveRegion() {
        char* p = static_cast<char*>(VirtualAlloc(
            nullptr, data_offset_ + kRegionSize,MEM_RESERVE, PAGE_READWRITE));

        if (p == nullptr) {
            return nullptr;
        }

        if (!VirtualAlloc(p, data_offset_, MEM_COMMIT, PAGE_READWRITE)) {
            VirtualFree(p, 0, MEM_RELEASE);
            return nullptr;
        }

        new(p) RegionHeader{
            .next_ = nullptr,
            .last_commited_page_idx_ = GetPagesCount(),
            .num_free_pages_ = GetPagesCount()
        };
        auto* region_header = reinterpret_cast<RegionHeader*>(p);

        RegionHeader** region = &regions_list_;
        while (*region != nullptr) {
            region = &(*region)->next_;
        }
        *region = region_header;
        return region_header;
    }


    uint16_t PageHeap::FindFreePageIdx(const RegionHeader* region) {
        const uint16_t count = GetPagesCount();
        uint16_t page_idx = region->last_commited_page_idx_;

        for (std::uint16_t visited = 0; visited < count; ++visited) {
            ++page_idx;
            if (page_idx >= count) {
                page_idx = 0;
            }

            if (region->page_statuses_[page_idx] == std::byte{0}) {
                return page_idx;
            }
        }
        return count;
    }

    uint16_t PageHeap::GetPagesCount() {
        return kRegionSize / kPageSize;
    }

    std::byte* PageHeap::GetPageAddress(RegionHeader* region, uint16_t page_idx) const {
        auto* base = reinterpret_cast<std::byte*>(region);
        return base + data_offset_ + page_idx * kPageSize;
    }

    Page::PageMetadata* PageHeap::GetPageMetadataAddress( RegionHeader* region, uint16_t page_idx) {
        auto* base = reinterpret_cast<std::byte*>(region);
        auto* metadata = base + sizeof(RegionHeader);
        return reinterpret_cast<Page::PageMetadata*>(metadata + page_idx * sizeof(Page::PageMetadata));
    }


    // FSA

    FSA::FSA(size_t blockSize, PageHeap* pageHeap) :
        block_size_(blockSize), num_blocks_per_page_(PageHeap::GetPageSize() / blockSize),
        num_allocated_blocks_(0), first_free_page_(nullptr), page_heap_(pageHeap) {
    }

    FSA::~FSA() {
        Destroy();
    }

    void FSA::Init() {
        // тут можно взять из page heap одну страницу, но это делается в Allocate по неободимости
    }

    void FSA::Destroy() {
        assert(num_allocated_blocks_ == 0 && "FSA still has allocated blocks");
        first_free_page_ = nullptr;
        num_allocated_blocks_ = 0;
    }

    void* FSA::Allocate() {
        Page::PageMetadata* page;
        if (first_free_page_ == nullptr) {
            page = AddPage();
            if (page == nullptr) {
                return nullptr;
            }
        } else {
            page = first_free_page_;
        }

        if (page->num_initialized_blocks_ < num_blocks_per_page_) {
            auto* p = reinterpret_cast<uint16_t*>(
                static_cast<char*>(page->page_) + (page->num_initialized_blocks_ * block_size_)
                );
            *p = page->num_initialized_blocks_ + 1;
            page->num_initialized_blocks_++;
        }

        assert(page->num_free_blocks_ > 0);

        void* ret = static_cast<char*>(page->page_) + page->next_free_block_idx_ * block_size_;

        --page->num_free_blocks_;
        if (page->num_free_blocks_ != 0) {
            page->next_free_block_idx_ = *reinterpret_cast<uint16_t*>(
                static_cast<char*>(page->page_) + page->next_free_block_idx_ * block_size_
                );
        } else {
            page->next_free_block_idx_ = num_blocks_per_page_;
            RemovePageFromFreeList(page);
        }

        ++num_allocated_blocks_;
        return ret;
    }

    void FSA::Free(void* ptr, Page::PageMetadata* page_meta) {
        if (!TryFree(ptr, page_meta)) {
            assert(false && "Pointer does not refer to an allocated FSA block");
        }
    }

    bool FSA::TryFree(void* ptr, Page::PageMetadata* page_meta) {
        if (!CheckBlockBeforeFree(ptr, page_meta)) {
            return false;
        }

        *static_cast<uint16_t*>(ptr) = page_meta->next_free_block_idx_;

        page_meta->next_free_block_idx_ = (static_cast<char*>(ptr)
            - static_cast<char*>(page_meta->page_)) / block_size_;

        --num_allocated_blocks_;
        ++page_meta->num_free_blocks_;
        if (page_meta->num_free_blocks_ == 1) {
            AddPageToFreeList(page_meta);
        }

        if (page_meta->num_free_blocks_ == num_blocks_per_page_ &&
            page_heap_->ReturnPage(page_meta->page_)) {
            RemovePageFromFreeList(page_meta);
        }
        return true;
    }

#ifndef NDEBUG
    void FSA::DumpStat() const {
        size_t num_free_blocks = 0;
        for (const auto* page = first_free_page_; page != nullptr; page = page->next_) {
            num_free_blocks += page->num_free_blocks_;
        }

        std::cout << block_size_ << " bytes, allocated " << num_allocated_blocks_
                  << ", free " << num_free_blocks << '\n';
    }
#endif

    Page::PageMetadata* FSA::AddPage() {
        Page page = page_heap_->GivePage();
        if (page.metadata_ == nullptr) {
            return nullptr;
        }
        auto* page_meta = static_cast<Page::PageMetadata*>(page.metadata_);
        new(page_meta) Page::PageMetadata{.page_ = page.page_,
            .num_free_blocks_ = num_blocks_per_page_,
            .num_initialized_blocks_ = 0,
            .block_size_ = block_size_
        };

        AddPageToFreeList(page_meta);

        return static_cast<Page::PageMetadata*>(page.metadata_);
    }

    void FSA::RemovePageFromFreeList(Page::PageMetadata* page) {

        if (page->prev_ != nullptr) {
            page->prev_->next_ = page->next_;
        }
        if (page->next_ != nullptr) {
            page->next_->prev_ = page->prev_;
        }

        if (first_free_page_ == page) {
            first_free_page_ = page->next_;
        }

        page->prev_ = nullptr;
        page->next_ = nullptr;
    }

    void FSA::AddPageToFreeList(Page::PageMetadata* page_meta) {
        assert(page_meta->num_free_blocks_ > 0);

        Page::PageMetadata* tmp = first_free_page_;

        if (tmp != nullptr) {
            while (tmp->next_ != nullptr) {

                if (tmp->next_->page_ > page_meta->page_) {
                    page_meta->prev_ = tmp;
                    page_meta->next_ = tmp->next_;

                    tmp->next_->prev_ = page_meta;
                    tmp->next_ = page_meta;

                    return;
                }

                tmp = tmp->next_;
            }

            page_meta->prev_ = tmp;
            page_meta->next_ = nullptr;

            tmp->next_ = page_meta;

        } else {
            first_free_page_ = page_meta;
            page_meta->prev_ = nullptr;
            page_meta->next_ = nullptr;
        }
    }

    bool FSA::CheckBlockBeforeFree(void* ptr, const Page::PageMetadata* page_meta) const {
        const std::uintptr_t offset = reinterpret_cast<std::uintptr_t>(ptr)
            - reinterpret_cast<std::uintptr_t>(page_meta->page_);
        const size_t index = offset / block_size_;

        if (offset % block_size_ != 0 || index >= page_meta->num_initialized_blocks_) {
            return false;
        }

        return !IsBlockFree(*page_meta, index);
    }

    // FSA HEAP

    FSAHeap::FSAHeap() :
        page_heap_(PageHeap()),
        fsa_list_{
        FSA(kFSASizes[0], &page_heap_),
        FSA(kFSASizes[1], &page_heap_),
        FSA(kFSASizes[2], &page_heap_),
        FSA(kFSASizes[3], &page_heap_),
        FSA(kFSASizes[4], &page_heap_),
        FSA(kFSASizes[5], &page_heap_)
    } {}

    void FSAHeap::Init() {
        page_heap_.Init();
        for (auto& fsa : fsa_list_) {
            fsa.Init();
        }
    }

    void FSAHeap::Destroy() {
        for (auto& fsa : fsa_list_) {
            fsa.Destroy();
        }
        page_heap_.Destroy();
    }

    void* FSAHeap::Allocate(size_t size) {
        for (size_t i = 0; i < kNumFSA; ++i) {
            if (size <= kFSASizes[i]) {
                return fsa_list_[i].Allocate();
            }
        }
        return nullptr;
    }

    void FSAHeap::Free(void* ptr) {
        if (!TryFree(ptr)) {
            assert(false && "Pointer does not refer to an allocated FSA block");
        }
    }

    bool FSAHeap::TryFree(void* ptr) {
        Page::PageMetadata* page_meta = page_heap_.GetPageMetadata(ptr);

        if (page_meta == nullptr) {
            return false;
        }

        for (size_t i = 0; i < kNumFSA; ++i) {
            if (kFSASizes[i] == page_meta->block_size_) {
                return fsa_list_[i].TryFree(ptr, page_meta);
            }
        }
        return false;
    }

#ifndef NDEBUG
    void FSAHeap::DumpStat() const {
        std::cout << "\n===================\n";
        std::cout << "-- FSA blocks --\n";
        for (const auto& fsa : fsa_list_) {
            fsa.DumpStat();
        }
        page_heap_.DumpStat();
        std::cout << "===================\n";
    }

    void FSAHeap::DumpBlocks() const {
        page_heap_.DumpBlocks();
    }
#endif
}
