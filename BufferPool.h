//
// Created by apostoldaniel854 on 9/7/25.
//

#ifndef SOITROWS_BUFFERPOOL_H
#define SOITROWS_BUFFERPOOL_H

#endif //SOITROWS_BUFFERPOOL_H

#pragma once


#include <unordered_map>
#include <list>
#include <memory>
#include <mutex>
#include "FileManager.h"

class BufferPool {
private:
    struct BufferFrame {
        std::unique_ptr<Page> page;
        bool is_dirty;
        uint32_t pin_count;  // Number of active references

        BufferFrame(std::unique_ptr<Page> p)
            : page(std::move(p)), is_dirty(false), pin_count(0) {}
    };

    // Core data structures
    std::unordered_map<uint32_t, std::unique_ptr<BufferFrame>> buffer_frames;
    std::list<uint32_t> lru_list;  // Most recent at front, LRU at back
    std::unordered_map<uint32_t, std::list<uint32_t>::iterator> lru_iterators;

    // Configuration
    size_t max_pages;
    FileManager* file_manager;

    // Statistics
    uint64_t cache_hits;
    uint64_t cache_misses;
    uint64_t page_evictions;

    // Thread safety (basic for now)
    mutable std::mutex pool_mutex;

    // Helper methods
    void move_to_front(uint32_t page_id);
    void add_to_front(uint32_t page_id);
    void remove_from_lru(uint32_t page_id);
    uint32_t evict_lru_page();
    void flush_page_internal(uint32_t page_id);

public:
    BufferPool(size_t max_pages, FileManager* fm);
    ~BufferPool();

    // Core operations
    Page* get_page(uint32_t page_id);
    Page* new_page(uint32_t& page_id);  // Allocates new page and returns it
    void unpin_page(uint32_t page_id, bool is_dirty = false);

    // Explicit flushing
    void flush_page(uint32_t page_id);
    void flush_all_dirty_pages();

    // Management
    bool delete_page(uint32_t page_id);
    size_t get_pool_size() const;
    double get_hit_rate() const;

    // Statistics and debugging
    void print_stats() const;
    void print_pool_state() const;
};