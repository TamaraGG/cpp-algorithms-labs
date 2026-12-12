//
// Created by gonch2 on 04.12.2026.
//

#include "FixedSizeAllocator.h"

#include <cassert>
#include <iterator>
#include <windows.h>
#include <new>
#include <ranges>

namespace fixed_size_allocator {
    // PAGE HEAP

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
        RegionHeader* region = regions_list_;
        while (region != nullptr) {
            RegionHeader* nextRegion = region->next_;
            if (!VirtualFree(region, 0, MEM_RELEASE)) {
                assert(false && "Failed to release region.");
            }
            region = nextRegion;
        }
        regions_list_ = nullptr;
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
            free_page_idx = 0;
        }

        region->page_statuses_[free_page_idx] = std::byte{1};

        void* page_ptr = GetPageAddress(region, free_page_idx);
        Page::PageMetadata* page_meta_ptr = GetPageMetadataAddress(region, free_page_idx);

        region->last_commited_page_idx_ = free_page_idx;
        --region->num_free_pages_;

        if (!VirtualAlloc(page_ptr, kPageSize, MEM_COMMIT, PAGE_READWRITE)) {
            assert(false && "Failed to commit page.");
            return Page{.metadata_ = nullptr, .page_ = nullptr};
        }

        return Page{.metadata_ = page_meta_ptr, .page_ = page_ptr};
    }

    void PageHeap::ReturnPage(void* page) {
        RegionHeader* region = regions_list_;
        while (region != nullptr) {
            const auto begin = reinterpret_cast<std::uintptr_t>(GetPageAddress(region, 0));
            const auto address = reinterpret_cast<std::uintptr_t>(page);

            if (address >= begin && address - begin < kRegionSize) {
                const auto offset = address - begin;
                const auto page_idx = static_cast<uint16_t>(offset / kPageSize);

                assert(offset  % kPageSize == 0);
                assert(region->page_statuses_[page_idx] == std::byte{1});

                region->page_statuses_[page_idx] = std::byte{0};
                ++region->num_free_pages_;

                if (!VirtualFree(GetPageAddress(region, page_idx), kPageSize, MEM_DECOMMIT)) {
                    assert(false && "Failed to decommit page");
                    return;
                }
                region->page_statuses_[page_idx] = std::byte{0};
                ++region->num_free_pages_;
                return;
            }
            region = region->next_;
        }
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

    PageHeap::RegionHeader* PageHeap::ReserveRegion() {
        char* p = static_cast<char*>(VirtualAlloc(
            nullptr, data_offset_ + kRegionSize,MEM_RESERVE, PAGE_READWRITE));

        if (!VirtualAlloc(p, data_offset_, MEM_COMMIT, PAGE_READWRITE)) {
            assert(false && "Failed to commit region's metadata memory.");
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
        for (uint16_t free_page_idx = region->last_commited_page_idx_ + 1;
             free_page_idx < GetPagesCount();
             ++free_page_idx) {

            if (region->page_statuses_[free_page_idx] == std::byte{0}) {
                return free_page_idx;
            }}

        for (uint16_t free_page_idx = 0;
             free_page_idx < region->last_commited_page_idx_;
             ++free_page_idx) {

            if (region->page_statuses_[free_page_idx] == std::byte{0}) {
                return free_page_idx;
            }}

        return GetPagesCount();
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
        num_pages_(0), first_free_page_(nullptr), page_heap_(pageHeap) {
    }

    FSA::~FSA() {
        Destroy();
    }

    void FSA::Init() {
        // тут можно взять из page heap одну страницу, но это делается в Allocate по неободимости
    }

    void FSA::Destroy() {
        assert(num_pages_ == 0 && "FSA still has allocated blocks");
        first_free_page_ = nullptr;
        num_pages_ = 0;
    }

    void* FSA::Allocate() {
        Page::PageMetadata* page;
        if (first_free_page_ == nullptr) {
            page = AddPage();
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

        return ret;
    }

    void FSA::Free(void* ptr, Page::PageMetadata* page_meta) {

        if (page_meta->num_free_blocks_ == 0) {
            AddPageToFreeList(page_meta);
        }

        *static_cast<uint16_t*>(ptr) = page_meta->next_free_block_idx_;

        page_meta->next_free_block_idx_ = (static_cast<char*>(ptr)
            - static_cast<char*>(page_meta->page_)) / block_size_;

        ++page_meta->num_free_blocks_;

        if (page_meta->num_free_blocks_ == num_blocks_per_page_) {
            RemovePageFromFreeList(page_meta);
            page_heap_->ReturnPage(page_meta->page_);

            --num_pages_;
        }
    }

    Page::PageMetadata* FSA::AddPage() {
        Page page = page_heap_->GivePage();
        auto* page_meta = static_cast<Page::PageMetadata*>(page.metadata_);
        new(page_meta) Page::PageMetadata{.page_ = page.page_,
            .num_free_blocks_ = num_blocks_per_page_,
            .num_initialized_blocks_ = 0,
            .block_size_ = block_size_
        };

        AddPageToFreeList(page_meta);
        ++num_pages_;

        return static_cast<Page::PageMetadata*>(page.metadata_);
    }

    void FSA::RemovePageFromFreeList(Page::PageMetadata* page) {
        assert(page->num_free_blocks_ == num_blocks_);
        assert(page->num_initialized_blocks_ == num_blocks_);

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
        page->next_free_block_idx_ = num_blocks_per_page_;
        page->num_free_blocks_ = 0;
        page->num_initialized_blocks_ = num_blocks_per_page_;
    }

    void FSA::AddPageToFreeList(Page::PageMetadata* page_meta) {
        assert(page_meta->num_free_blocks_ > 0);

        Page::PageMetadata* tmp = first_free_page_;

        if (tmp != nullptr) {
            while (tmp->next_ != nullptr) {
                assert (tmp->page_ == page_meta->page_);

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
        Page::PageMetadata* page_meta = page_heap_.GetPageMetadata(ptr);

        if (page_meta == nullptr) {
            assert(false && "Pointer does not belong to an active page");
            return;
        }

        for (size_t i = 0; i < kNumFSA; ++i) {
            if (kFSASizes[i] == page_meta->block_size_) {
                fsa_list_[i].Free(ptr, page_meta);
                return;
            }
        }
    }
}
