//
// Created by apostoldaniel854 on 9/7/25.
//

#include "Page.h"

Page::Page(uint32_t page_id) {
    std::memset(&header, 0, sizeof(header));
    header.page_id = page_id;
    header.page_type = 0; // data page
    header.record_count = 0;
    header.next_free_page = 0;
    data.fill(0);
}

bool Page::can_insert() const {
    return header.record_count < RECORDS_PER_PAGE;
}

std::optional<uint16_t> Page::insert_record(const std::array<uint8_t, RECORD_SIZE>& record) {
    if (!can_insert()) {
        return std::nullopt;
    }

    uint16_t slot = header.record_count;
    size_t offset = HEADER_SIZE + (slot * RECORD_SIZE);

    // Copy record data
    std::memcpy(data.data() + (slot * RECORD_SIZE), record.data(), RECORD_SIZE);

    // Update header
    header.record_count++;

    // Recalculate checksum (excluding the checksum field itself)
    update_checksum();

    return slot;
}

void Page::update_checksum() {
    // Save current checksum
    uint32_t old_checksum = header.checksum;
    header.checksum = 0; // Zero out for calculation

    // Calculate checksum over entire page
    uint32_t checksum = 0;

    // Checksum the header (excluding checksum field)
    const auto* header_bytes = reinterpret_cast<const uint8_t*>(&header);
    for (size_t i = 0; i < sizeof(PageHeader); ++i) {
        checksum = checksum * 31 + header_bytes[i]; // Simple polynomial rolling hash
    }

    // Checksum the data section (only used portion)
    for (size_t i = 0; i < header.record_count * RECORD_SIZE; ++i) {
        checksum = checksum * 31 + data[i];
    }

    header.checksum = checksum;
}

bool Page::verify_checksum() const {
    uint32_t stored_checksum = header.checksum;

    // Create a copy to calculate checksum without modifying original
    Page temp_page = *this;
    temp_page.header.checksum = 0;
    temp_page.update_checksum();

    return temp_page.header.checksum == stored_checksum;
};


std::optional<std::array<uint8_t, RECORD_SIZE>> Page::get_record(uint16_t slot) const {
    // Bounds check
    if (slot >= header.record_count) {
        return std::nullopt;
    }

    // Calculate offset in data array
    size_t data_offset = slot * RECORD_SIZE;

    // Copy record data
    std::array<uint8_t, RECORD_SIZE> record;
    std::memcpy(record.data(), data.data() + data_offset, RECORD_SIZE);

    return record;
}

void Page::serialize(uint8_t* buffer) const {
    // Copy header
    std::memcpy(buffer, &header, sizeof(PageHeader));

    // Copy data section
    std::memcpy(buffer + HEADER_SIZE, data.data(), PAGE_SIZE - HEADER_SIZE);
}

Page Page::deserialize(const uint8_t* buffer) {
    Page page(0); // Temporary page_id, will be overwritten

    // Copy header
    std::memcpy(&page.header, buffer, sizeof(PageHeader));

    // Copy data section
    std::memcpy(page.data.data(), buffer + HEADER_SIZE, PAGE_SIZE - HEADER_SIZE);

    // Verify checksum
    if (!page.verify_checksum()) {
        throw std::runtime_error("Page checksum verification failed - data corruption detected");
    }

    return page;
}

// Utility method to get raw page data for file I/O
std::array<uint8_t, PAGE_SIZE> Page::to_bytes() const {
    std::array<uint8_t, PAGE_SIZE> buffer;
    serialize(buffer.data());
    return buffer;
}

// Factory method to create page from raw bytes
Page Page::from_bytes(const std::array<uint8_t, PAGE_SIZE>& buffer) {
    return deserialize(buffer.data());
}

void Page::print_info() const {
    std::cout << "Page ID: " << header.page_id << "\n"
              << "Page Type: " << static_cast<int>(header.page_type) << "\n"
              << "Record Count: " << header.record_count << "\n"
              << "Checksum: 0x" << std::hex << header.checksum << std::dec << "\n"
              << "Space Used: " << (header.record_count * RECORD_SIZE) << " bytes\n"
              << "Space Available: " << ((RECORDS_PER_PAGE - header.record_count) * RECORD_SIZE) << " bytes\n";
}

// Check if page is full
bool Page::is_full() const {
    return header.record_count >= RECORDS_PER_PAGE;
}

// Get utilization percentage
double Page::get_utilization() const {
    return static_cast<double>(header.record_count) / RECORDS_PER_PAGE * 100.0;
}


