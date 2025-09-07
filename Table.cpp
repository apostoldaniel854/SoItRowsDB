#include "Table.h"

Table::Table(const std::string& name, uint32_t id, BufferPool* bp)
    : table_name(name), table_id(id), buffer_pool(bp), total_records(0) {
    
    if (bp == nullptr) {
        throw std::invalid_argument("BufferPool cannot be null");
    }
    
    // Try to load existing table metadata
    // For now, we'll start with an empty table
    // In a real system, this would check for existing metadata pages
    
    std::cout << "Created table '" << name << "' with ID " << id << "\n";
}

Table::~Table() {
    // In a real system, we'd save metadata here
    // For now, just print stats
    print_table_info();
}

RecordId Table::insert_record(const std::array<uint8_t, RECORD_SIZE>& record) {
    Page* page = get_page_with_space();
    
    if (page == nullptr) {
        // Need to allocate a new page
        page = allocate_new_data_page();
    }
    
    auto slot = page->insert_record(record);
    if (!slot.has_value()) {
        throw std::runtime_error("Failed to insert record - page should have had space");
    }
    
    // Unpin page as dirty (we modified it)
    buffer_pool->unpin_page(page->get_page_id(), true);
    
    total_records++;
    
    return RecordId(page->get_page_id(), slot.value());
}

std::optional<std::array<uint8_t, RECORD_SIZE>> Table::get_record(const RecordId& record_id) {
    // Verify this page belongs to our table
    bool page_belongs_to_table = false;
    for (uint32_t page_id : data_page_ids) {
        if (page_id == record_id.page_id) {
            page_belongs_to_table = true;
            break;
        }
    }
    
    if (!page_belongs_to_table) {
        return std::nullopt;
    }
    
    Page* page = buffer_pool->get_page(record_id.page_id);
    auto record = page->get_record(record_id.slot);
    buffer_pool->unpin_page(record_id.page_id, false);  // Read-only access
    
    return record;
}

bool Table::delete_record(const RecordId& record_id) {
    // For now, we'll implement "tombstone" deletion
    // In a real system, you'd mark records as deleted rather than actually removing them
    
    // Verify record exists
    auto record = get_record(record_id);
    if (!record.has_value()) {
        return false;
    }
    
    // For this simple implementation, we'll zero out the record
    // A real system would use a more sophisticated deletion scheme
    std::array<uint8_t, RECORD_SIZE> tombstone;
    tombstone.fill(0);
    
    Page* page = buffer_pool->get_page(record_id.page_id);
    
    // This is a hack - we'd need to modify Page to support record updates
    // For now, let's just mark this as a limitation
    buffer_pool->unpin_page(record_id.page_id, false);
    
    // TODO: Implement proper record deletion
    total_records--;  // Optimistic decrement
    
    return true;
}

Page* Table::get_page_with_space() {
    // Look for an existing page with space
    for (uint32_t page_id : data_page_ids) {
        Page* page = buffer_pool->get_page(page_id);
        
        if (page->can_insert()) {
            // Found a page with space - but don't unpin yet!
            // Caller will unpin after using the page
            return page;
        } else {
            // This page is full, unpin it
            buffer_pool->unpin_page(page_id, false);
        }
    }
    
    return nullptr;  // No pages with space
}

Page* Table::allocate_new_data_page() {
    uint32_t new_page_id;
    Page* page = buffer_pool->new_page(new_page_id);
    
    data_page_ids.push_back(new_page_id);
    
    std::cout << "Allocated new data page " << new_page_id 
              << " for table '" << table_name << "'\n";
    
    return page;
}

void Table::print_table_info() const {
    std::cout << "\n=== Table: " << table_name << " ===\n"
              << "Table ID: " << table_id << "\n"
              << "Total Records: " << total_records << "\n"
              << "Data Pages: " << data_page_ids.size() << "\n"
              << "Space Utilization: " << get_space_utilization() << "%\n";
    
    if (!data_page_ids.empty()) {
        std::cout << "Page IDs: ";
        for (size_t i = 0; i < data_page_ids.size(); ++i) {
            if (i > 0) std::cout << ", ";
            std::cout << data_page_ids[i];
        }
        std::cout << "\n";
    }
}

double Table::get_space_utilization() const {
    if (data_page_ids.empty()) return 0.0;
    
    uint64_t total_capacity = data_page_ids.size() * RECORDS_PER_PAGE;
    return (static_cast<double>(total_records) / total_capacity) * 100.0;
}

// Iterator implementation
Table::RecordIterator::RecordIterator(Table* t, bool is_end) 
    : table(t), current_page_index(0), current_slot(0), current_page(nullptr) {
    
    if (is_end || table->data_page_ids.empty()) {
        current_page_index = table->data_page_ids.size();  // End position
        return;
    }
    
    // Start at first page
    current_page = table->buffer_pool->get_page(table->data_page_ids[0]);
    advance_to_next_valid_record();
}

void Table::RecordIterator::advance_to_next_valid_record() {
    while (current_page_index < table->data_page_ids.size()) {
        if (current_page != nullptr) {
            // Check if current slot has a valid record
            if (current_slot < current_page->get_record_count()) {
                return;  // Found valid record
            }
            
            // Unpin current page and move to next
            table->buffer_pool->unpin_page(current_page->get_page_id(), false);
            current_page = nullptr;
        }
        
        // Move to next page
        current_page_index++;
        current_slot = 0;
        
        if (current_page_index < table->data_page_ids.size()) {
            uint32_t page_id = table->data_page_ids[current_page_index];
            current_page = table->buffer_pool->get_page(page_id);
        }
    }
    
    // Reached end
    current_page = nullptr;
}

Table::RecordIterator& Table::RecordIterator::operator++() {
    current_slot++;
    advance_to_next_valid_record();
    return *this;
}

bool Table::RecordIterator::operator==(const RecordIterator& other) const {
    return table == other.table && 
           current_page_index == other.current_page_index && 
           current_slot == other.current_slot;
}

Table::RecordIterator::RecordEntry Table::RecordIterator::operator*() const {
    if (current_page == nullptr || current_page_index >= table->data_page_ids.size()) {
        throw std::runtime_error("Iterator dereferenced at end position");
    }
    
    auto record = current_page->get_record(current_slot);
    if (!record.has_value()) {
        throw std::runtime_error("Iterator pointing to invalid record");
    }
    
    uint32_t page_id = table->data_page_ids[current_page_index];
    return RecordEntry{RecordId(page_id, current_slot), record.value()};
}

Table::RecordIterator Table::begin() {
    return RecordIterator(this, false);
}

Table::RecordIterator Table::end() {
    return RecordIterator(this, true);
}