#pragma once

#include <vector>
#include <string>
#include <optional>
#include <memory>
#include "BufferPool.h"

// Record addressing: combine page_id and slot for global record ID
struct RecordId {
    uint32_t page_id;
    uint16_t slot;
    
    RecordId(uint32_t p, uint16_t s) : page_id(p), slot(s) {}
    
    // Convert to/from single uint64_t for external APIs
    uint64_t to_uint64() const {
        return (static_cast<uint64_t>(page_id) << 16) | slot;
    }
    
    static RecordId from_uint64(uint64_t id) {
        return RecordId(static_cast<uint32_t>(id >> 16), static_cast<uint16_t>(id & 0xFFFF));
    }
    
    bool operator==(const RecordId& other) const {
        return page_id == other.page_id && slot == other.slot;
    }
};

class Table {
private:
    struct TableMetadata {
        uint32_t table_id;
        uint32_t num_pages;
        uint32_t total_records;
        uint8_t reserved[20];
    } __attribute__((packed));
    
    std::string table_name;
    uint32_t table_id;
    BufferPool* buffer_pool;
    
    // Track which pages belong to this table
    std::vector<uint32_t> data_page_ids;
    
    // Statistics
    uint64_t total_records;
    
    // Helper methods
    Page* get_page_with_space();
    Page* allocate_new_data_page();
    void load_metadata();
    void save_metadata();

public:
    Table(const std::string& name, uint32_t id, BufferPool* bp);
    ~Table();
    
    // Core record operations
    RecordId insert_record(const std::array<uint8_t, RECORD_SIZE>& record);
    std::optional<std::array<uint8_t, RECORD_SIZE>> get_record(const RecordId& record_id);
    bool delete_record(const RecordId& record_id);  // Mark as deleted
    
    // Table information
    const std::string& get_name() const { return table_name; }
    uint32_t get_id() const { return table_id; }
    uint64_t get_record_count() const { return total_records; }
    size_t get_page_count() const { return data_page_ids.size(); }
    
    // Table scanning
    class RecordIterator {
    private:
        Table* table;
        size_t current_page_index;
        uint16_t current_slot;
        Page* current_page;
        
        void advance_to_next_valid_record();
        
    public:
        RecordIterator(Table* t, bool is_end = false);
        
        bool operator==(const RecordIterator& other) const;
        bool operator!=(const RecordIterator& other) const { return !(*this == other); }
        
        RecordIterator& operator++();
        
        struct RecordEntry {
            RecordId id;
            std::array<uint8_t, RECORD_SIZE> data;
        };
        
        RecordEntry operator*() const;
    };
    
    RecordIterator begin();
    RecordIterator end();
    
    // Utility
    void print_table_info() const;
    double get_space_utilization() const;
};