#include "BufferPool.h"

#include <iostream>


BufferPool::BufferPool(size_t max_pages, FileManager* fm)
    : max_pages(max_pages), file_manager(fm), 
      cache_hits(0), cache_misses(0), page_evictions(0) {
    
    if (max_pages == 0) {
        throw std::invalid_argument("Buffer pool size must be greater than 0");
    }
    if (fm == nullptr) {
        throw std::invalid_argument("FileManager cannot be null");
    }
    
    std::cout << "Created buffer pool with " << max_pages << " page capacity\n";
}

BufferPool::~BufferPool() {
    std::lock_guard<std::mutex> lock(pool_mutex);
    flush_all_dirty_pages();
    print_stats();
}

Page* BufferPool::get_page(uint32_t page_id) {
    std::lock_guard<std::mutex> lock(pool_mutex);
    
    // Check if page is already in buffer pool
    auto it = buffer_frames.find(page_id);
    if (it != buffer_frames.end()) {
        // Cache hit!
        cache_hits++;
        BufferFrame* frame = it->second.get();
        frame->pin_count++;
        move_to_front(page_id);
        return frame->page.get();
    }
    
    // Cache miss - need to load from disk
    cache_misses++;
    
    // Check if we need to evict a page first
    if (buffer_frames.size() >= max_pages) {
        uint32_t evicted_page_id = evict_lru_page();
        if (evicted_page_id == UINT32_MAX) {
            // All pages are pinned!
            throw std::runtime_error("Buffer pool full - all pages are pinned");
        }
    }
    
    // Load page from disk
    Page loaded_page = file_manager->read_page(page_id);
    auto page_ptr = std::make_unique<Page>(std::move(loaded_page));
    
    // Create buffer frame
    auto frame = std::make_unique<BufferFrame>(std::move(page_ptr));
    frame->pin_count = 1;  // Caller gets a pin
    
    // Add to buffer pool
    BufferFrame* frame_ptr = frame.get();
    buffer_frames[page_id] = std::move(frame);
    add_to_front(page_id);
    
    return frame_ptr->page.get();
}

Page* BufferPool::new_page(uint32_t& page_id) {
    std::lock_guard<std::mutex> lock(pool_mutex);
    
    // Allocate new page ID
    page_id = file_manager->allocate_new_page();
    
    // Check if we need to evict first
    if (buffer_frames.size() >= max_pages) {
        uint32_t evicted_page_id = evict_lru_page();
        if (evicted_page_id == UINT32_MAX) {
            throw std::runtime_error("Buffer pool full - cannot create new page");
        }
    }
    
    // Create new page in memory
    auto page_ptr = std::make_unique<Page>(page_id);
    auto frame = std::make_unique<BufferFrame>(std::move(page_ptr));
    frame->pin_count = 1;
    frame->is_dirty = true;  // New page needs to be written
    
    BufferFrame* frame_ptr = frame.get();
    buffer_frames[page_id] = std::move(frame);
    add_to_front(page_id);
    
    return frame_ptr->page.get();
}

void BufferPool::unpin_page(uint32_t page_id, bool is_dirty) {
    std::lock_guard<std::mutex> lock(pool_mutex);
    
    auto it = buffer_frames.find(page_id);
    if (it == buffer_frames.end()) {
        throw std::runtime_error("Cannot unpin page not in buffer pool: " + std::to_string(page_id));
    }
    
    BufferFrame* frame = it->second.get();
    if (frame->pin_count == 0) {
        throw std::runtime_error("Cannot unpin page with pin count 0: " + std::to_string(page_id));
    }
    
    frame->pin_count--;
    if (is_dirty) {
        frame->is_dirty = true;
    }
}

uint32_t BufferPool::evict_lru_page() {
    // Find LRU unpinned page
    for (auto it = lru_list.rbegin(); it != lru_list.rend(); ++it) {
        uint32_t candidate_page_id = *it;
        BufferFrame* frame = buffer_frames[candidate_page_id].get();
        
        if (frame->pin_count == 0) {
            // Found unpinned page - evict it
            if (frame->is_dirty) {
                flush_page_internal(candidate_page_id);
            }
            
            remove_from_lru(candidate_page_id);
            buffer_frames.erase(candidate_page_id);
            page_evictions++;
            
            return candidate_page_id;
        }
    }
    
    return UINT32_MAX;  // No unpinned pages found
}

void BufferPool::flush_page_internal(uint32_t page_id) {
    auto it = buffer_frames.find(page_id);
    if (it != buffer_frames.end() && it->second->is_dirty) {
        file_manager->write_page(*(it->second->page));
        it->second->is_dirty = false;
    }
}

void BufferPool::flush_page(uint32_t page_id) {
    std::lock_guard<std::mutex> lock(pool_mutex);
    flush_page_internal(page_id);
}

void BufferPool::flush_all_dirty_pages() {
    // Note: assumes caller holds lock
    for (auto& [page_id, frame] : buffer_frames) {
        if (frame->is_dirty) {
            file_manager->write_page(*(frame->page));
            frame->is_dirty = false;
        }
    }
    file_manager->flush();
}

// LRU list management helpers
void BufferPool::move_to_front(uint32_t page_id) {
    remove_from_lru(page_id);
    add_to_front(page_id);
}

void BufferPool::add_to_front(uint32_t page_id) {
    lru_list.push_front(page_id);
    lru_iterators[page_id] = lru_list.begin();
}

void BufferPool::remove_from_lru(uint32_t page_id) {
    auto it = lru_iterators.find(page_id);
    if (it != lru_iterators.end()) {
        lru_list.erase(it->second);
        lru_iterators.erase(it);
    }
}

double BufferPool::get_hit_rate() const {
    std::lock_guard<std::mutex> lock(pool_mutex);
    uint64_t total_requests = cache_hits + cache_misses;
    return total_requests > 0 ? static_cast<double>(cache_hits) / total_requests : 0.0;
}

void BufferPool::print_stats() const {
    std::lock_guard<std::mutex> lock(pool_mutex);
    std::cout << "\n=== Buffer Pool Statistics ===\n"
              << "Cache hits: " << cache_hits << "\n"
              << "Cache misses: " << cache_misses << "\n"
              << "Hit rate: " << (get_hit_rate() * 100.0) << "%\n"
              << "Page evictions: " << page_evictions << "\n"
              << "Current pool size: " << buffer_frames.size() << "/" << max_pages << "\n";
}